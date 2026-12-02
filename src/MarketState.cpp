#include "MarketState.hpp"

#include <algorithm>
#include <cctype>
#include <set>
#include <stdexcept>
#include <utility>

void AssetConfig::validate() const {
    if (ticker.empty() || ticker.size() > 12 ||
        !std::all_of(ticker.begin(), ticker.end(),
                     [](unsigned char c) { return std::isalnum(c) != 0; })) {
        throw std::invalid_argument("ticker deve ter de 1 a 12 letras ou dígitos");
    }
    if (tickSizeMinor <= 0 || tickSizeMinor > kMaxMoney) {
        throw std::invalid_argument("incremento mínimo deve ser positivo");
    }
    if (referencePriceMinor <= 0 || referencePriceMinor > kMaxMoney) {
        throw std::invalid_argument("preço de referência deve ser positivo");
    }
    if (!isOnTick(referencePriceMinor)) {
        throw std::invalid_argument("preço de referência deve ser múltiplo do incremento mínimo");
    }
}

bool MarketState::hasPortfolio(Id id) const {
    return std::any_of(portfolios.begin(), portfolios.end(),
                       [id](const Portfolio& portfolio) { return portfolio.id() == id; });
}

Portfolio& MarketState::requirePortfolio(Id id) {
    return const_cast<Portfolio&>(std::as_const(*this).requirePortfolio(id));
}

const Portfolio& MarketState::requirePortfolio(Id id) const {
    for (const Portfolio& portfolio : portfolios) {
        if (portfolio.id() == id) {
            return portfolio;
        }
    }
    throw std::out_of_range("participante " + std::to_string(id) + " não encontrado");
}

namespace {

void checkCounters(const MarketState& state) {
    if (state.round < 0 || state.nextParticipantId < 1 || state.nextOrderId < 1 ||
        state.nextTradeId < 1 || state.lastRoundsSeed < 0 || state.lastRoundsSeed > kMaxSeed) {
        throw std::invalid_argument("contadores inválidos");
    }
}

// Confere os IDs dos participantes e devolve o conjunto deles.
std::set<Id> collectParticipantIds(const MarketState& state) {
    std::set<Id> ids;
    for (const Portfolio& portfolio : state.portfolios) {
        if (portfolio.id() >= state.nextParticipantId || !ids.insert(portfolio.id()).second) {
            throw std::invalid_argument("participante " + std::to_string(portfolio.id()) +
                                        ": ID repetido ou fora do contador");
        }
    }
    return ids;
}

void checkOpenOrders(const MarketState& state, const std::set<Id>& participantIds) {
    for (const std::vector<Order>* side : {&state.book.bids(), &state.book.asks()}) {
        for (const Order& order : *side) {
            const std::string label = "ordem " + std::to_string(order.id);
            if (order.id >= state.nextOrderId) {
                throw std::invalid_argument(label + ": ID fora do contador");
            }
            if (participantIds.count(order.participantId) == 0) {
                throw std::invalid_argument(label + ": participante inexistente");
            }
            if (!state.asset.isOnTick(order.priceMinor)) {
                throw std::invalid_argument(label + ": preço fora do incremento mínimo");
            }
            if (order.priceMinor > kMaxMoney || order.originalQty > kMaxQuantity) {
                throw std::invalid_argument(label + ": preço ou quantidade acima do limite");
            }
        }
    }
    if (state.book.bestBid() && state.book.bestAsk() &&
        *state.book.bestBid() >= *state.book.bestAsk()) {
        throw std::invalid_argument("livro cruzado: melhor compra não é menor que a melhor venda");
    }
}

// Invariante central: o reservado em cada carteira é exatamente o que as
// ordens abertas daquele participante prendem.
void checkReservations(const MarketState& state) {
    for (const Portfolio& portfolio : state.portfolios) {
        const Holdings& holdings = portfolio.holdings();
        if (holdings.cashReserved != state.book.reservedCashOf(portfolio.id()) ||
            holdings.sharesReserved != state.book.reservedSharesOf(portfolio.id())) {
            throw std::invalid_argument("participante " + std::to_string(portfolio.id()) +
                                        ": reservas não batem com as ordens abertas");
        }
    }
}

void checkTrade(const MarketState& state, const std::set<Id>& participantIds, const Trade& trade,
                const Trade* previous) {
    const std::string label = "negócio " + std::to_string(trade.id);
    if (trade.id <= 0 || trade.id >= state.nextTradeId) {
        throw std::invalid_argument(label + ": ID fora do contador");
    }
    if (previous != nullptr && trade.id <= previous->id) {
        throw std::invalid_argument(label + ": IDs dos negócios devem ser estritamente crescentes");
    }
    if (trade.qty <= 0 || trade.qty > kMaxQuantity || !state.asset.isOnTick(trade.priceMinor) ||
        trade.priceMinor > kMaxMoney) {
        throw std::invalid_argument(label + ": quantidade ou preço inválidos");
    }
    if (trade.aggressorSide != Side::Buy && trade.aggressorSide != Side::Sell) {
        throw std::invalid_argument(label + ": lado agressor inválido");
    }
    if (trade.round < 0 || trade.round > state.round) {
        throw std::invalid_argument(label + ": rodada inválida");
    }
    if (previous != nullptr && trade.round < previous->round) {
        throw std::invalid_argument(label + ": rodadas dos negócios não podem diminuir");
    }
    if (participantIds.count(trade.buyerId) == 0 || participantIds.count(trade.sellerId) == 0 ||
        trade.buyerId == trade.sellerId) {
        throw std::invalid_argument(label + ": participantes inválidos");
    }
    if (trade.buyOrderId <= 0 || trade.sellOrderId <= 0 ||
        trade.buyOrderId >= state.nextOrderId || trade.sellOrderId >= state.nextOrderId) {
        throw std::invalid_argument(label + ": ordens fora do contador");
    }
    if (trade.buyOrderId == trade.sellOrderId) {
        throw std::invalid_argument(label + ": ordem de compra e de venda não podem ser a mesma");
    }
}

void checkTrades(const MarketState& state, const std::set<Id>& participantIds) {
    const Trade* previous = nullptr;
    for (const Trade& trade : state.trades) {
        checkTrade(state, participantIds, trade, previous);
        previous = &trade;
    }
}

void checkLastPrice(const MarketState& state) {
    if (state.trades.empty() != !state.lastPriceMinor.has_value()) {
        throw std::invalid_argument("último preço inconsistente com o histórico de negócios");
    }
    if (state.lastPriceMinor && *state.lastPriceMinor != state.trades.back().priceMinor) {
        throw std::invalid_argument("último preço difere do último negócio");
    }
}

}  // namespace

void MarketState::validate() const {
    asset.validate();
    checkCounters(*this);
    const std::set<Id> participantIds = collectParticipantIds(*this);
    checkOpenOrders(*this, participantIds);
    checkReservations(*this);
    checkTrades(*this, participantIds);
    // Falha cedo se o patrimônio de alguma carteira estourar int64.
    for (const Portfolio& portfolio : portfolios) {
        portfolio.equityAt(markPrice());
    }
    checkLastPrice(*this);
}
