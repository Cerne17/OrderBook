// Núcleo do MarketManager: regras de negócio, sem leitura nem impressão.
#include "MarketManager.hpp"

#include <stdexcept>
#include <utility>

#include "StateFile.hpp"

void MarketManager::setAsset(const AssetConfig& asset) {
    asset.validate();
    state_ = MarketState();
    state_.asset = asset;
}

AgentProfile MarketManager::generateProfile(AgentStyle style, const ProfileOverrides& overrides,
                                            Seed seed) {
    if (seed < 0 || seed > kMaxSeed) {
        throw std::invalid_argument("semente fora da faixa");
    }
    return bridge_.generateProfile(style, overrides, seed);
}

Id MarketManager::registerParticipant(const std::string& name, Money cash, Quantity shares,
                                      const std::optional<AgentProfile>& profile) {
    if (cash < 0 || cash > kMaxMoney || shares < 0 || shares > kMaxQuantity) {
        throw std::invalid_argument("caixa ou ações iniciais fora dos limites");
    }
    const Id id = state_.nextParticipantId;
    const Money initialEquity = checkedAdd(cash, checkedMul(state_.markPrice(), shares));
    // Constrói primeiro (valida) e só então altera o estado.
    Portfolio portfolio(id, name, Holdings{cash, 0, shares, 0}, initialEquity, profile);
    state_.portfolios.push_back(std::move(portfolio));
    ++state_.nextParticipantId;
    return id;
}

MatchResult MarketManager::processOrder(Id participantId, Side side, Quantity qty,
                                        Money limitPrice) {
    if (!state_.asset.isOnTick(limitPrice)) {
        throw std::invalid_argument("preço deve ser positivo e múltiplo de " +
                                    formatMoney(state_.asset.tickSizeMinor));
    }
    Portfolio& owner = state_.requirePortfolio(participantId);
    if (side == Side::Buy) {
        owner.reserveCash(checkedMul(limitPrice, qty));
    } else {
        owner.reserveShares(qty);
    }

    const Order order{state_.nextOrderId++, participantId, side, limitPrice, qty, qty, 0};
    MatchResult result = state_.book.submit(order, state_.round, state_.nextTradeId);
    result.orderId = order.id;
    settleTrades(order, result);
    if (result.selfTradeCancelledQty > 0) {
        releaseReservation(owner, side, result.selfTradeCancelledQty, limitPrice);
    }
    if (!result.trades.empty()) {
        state_.lastPriceMinor = result.trades.back().priceMinor;
        state_.trades.insert(state_.trades.end(), result.trades.begin(), result.trades.end());
    }
    return result;
}

void MarketManager::settleTrades(const Order& incoming, const MatchResult& result) {
    for (const Trade& trade : result.trades) {
        Portfolio& buyer = state_.requirePortfolio(trade.buyerId);
        Portfolio& seller = state_.requirePortfolio(trade.sellerId);
        // Compra entrante reservou pelo próprio limite; compra que estava no livro reservou
        // pelo preço dela, que é o preço do negócio.
        const Money buyerLimit =
            trade.aggressorSide == Side::Buy ? incoming.priceMinor : trade.priceMinor;
        buyer.settleBuy(trade.qty, trade.priceMinor, buyerLimit);
        seller.settleSell(trade.qty, trade.priceMinor);
    }
}

void MarketManager::releaseReservation(Portfolio& owner, Side side, Quantity qty,
                                       Money limitPrice) {
    if (side == Side::Buy) {
        owner.releaseCash(checkedMul(limitPrice, qty));
    } else {
        owner.releaseShares(qty);
    }
}

Order MarketManager::cancelOwnOrder(Id participantId, Id orderId) {
    Portfolio& owner = state_.requirePortfolio(participantId);
    const Order& open = state_.book.find(orderId);
    if (open.participantId != participantId) {
        throw std::invalid_argument("a ordem " + std::to_string(orderId) +
                                    " não pertence ao participante " +
                                    std::to_string(participantId));
    }
    const Order removed = state_.book.cancel(orderId);
    releaseReservation(owner, removed.side, removed.remainingQty, removed.priceMinor);
    return removed;
}

RoundSummary MarketManager::runRound(Seed seed) {
    if (seed < 0 || seed > kMaxSeed) {
        throw std::invalid_argument("semente fora da faixa");
    }
    RoundSummary summary;
    summary.round = state_.round + 1;
    const SuggestionBatch batch = bridge_.suggestOrders(state_, summary.round, seed);
    state_.round = summary.round;  // confirma a rodada após o retorno global válido
    state_.lastRoundsSeed = seed;
    summary.suggested = static_cast<std::int64_t>(batch.orders.size() + batch.malformed.size());
    summary.rejections = batch.malformed;

    // Cada sugestão é avaliada com os saldos já atualizados pelas anteriores.
    for (const SuggestedOrder& suggestion : batch.orders) {
        const std::string who = "agente " + std::to_string(suggestion.agentId);
        try {
            if (!state_.requirePortfolio(suggestion.agentId).isAgent()) {
                throw std::invalid_argument("não é um agente cadastrado");
            }
            const MatchResult result = processOrder(suggestion.agentId, suggestion.side,
                                                    suggestion.qty, suggestion.priceMinor);
            ++summary.accepted;
            summary.tradeCount += static_cast<std::int64_t>(result.trades.size());
        } catch (const std::exception& error) {
            summary.rejections.push_back(who + ": " + error.what());
        }
    }
    return summary;
}

Report MarketManager::report() {
    return bridge_.computeReport(state_);
}

void MarketManager::saveToFile(const std::string& path) const {
    saveState(state_, path);
}

void MarketManager::loadFromFile(const std::string& path) {
    state_ = loadState(path);
}
