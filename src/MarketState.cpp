#include "MarketState.hpp"

#include <algorithm>
#include <cctype>
#include <set>

#include "Errors.hpp"

namespace market {

void AssetConfig::validate() const {
    if (ticker.empty() || ticker.size() > 12 ||
        !std::all_of(ticker.begin(), ticker.end(),
                     [](unsigned char c) { return std::isalnum(c) != 0; })) {
        throw ValidationError("ticker deve ter de 1 a 12 letras ou dígitos");
    }
    if (tickSizeMinor <= 0 || tickSizeMinor > kMaxMoney) {
        throw ValidationError("incremento mínimo deve ser positivo");
    }
    if (referencePriceMinor <= 0 || referencePriceMinor > kMaxMoney) {
        throw ValidationError("preço de referência deve ser positivo");
    }
    if (!isOnTick(referencePriceMinor)) {
        throw ValidationError("preço de referência deve ser múltiplo do incremento mínimo");
    }
}

bool MarketState::hasPortfolio(Id id) const {
    return std::any_of(portfolios.begin(), portfolios.end(),
                       [id](const Portfolio& portfolio) { return portfolio.id() == id; });
}

Portfolio& MarketState::requirePortfolio(Id id) {
    for (Portfolio& portfolio : portfolios) {
        if (portfolio.id() == id) {
            return portfolio;
        }
    }
    throw NotFoundError("participante " + std::to_string(id) + " não encontrado");
}

const Portfolio& MarketState::requirePortfolio(Id id) const {
    for (const Portfolio& portfolio : portfolios) {
        if (portfolio.id() == id) {
            return portfolio;
        }
    }
    throw NotFoundError("participante " + std::to_string(id) + " não encontrado");
}

void MarketState::validate() const {
    asset.validate();

    if (counters.round < 0 || counters.nextParticipantId < 1 || counters.nextOrderId < 1 ||
        counters.nextTradeId < 1 || counters.lastRoundsSeed < 0 ||
        counters.lastRoundsSeed > kMaxSeed) {
        throw ValidationError("contadores inválidos");
    }

    std::set<Id> participantIds;
    for (const Portfolio& portfolio : portfolios) {
        if (portfolio.id() >= counters.nextParticipantId ||
            !participantIds.insert(portfolio.id()).second) {
            throw ValidationError("participante " + std::to_string(portfolio.id()) +
                                  ": ID repetido ou fora do contador");
        }
    }

    for (const std::vector<Order>* side : {&book.bids(), &book.asks()}) {
        for (const Order& order : *side) {
            const std::string label = "ordem " + std::to_string(order.id);
            if (order.id >= counters.nextOrderId) {
                throw ValidationError(label + ": ID fora do contador");
            }
            if (participantIds.count(order.participantId) == 0) {
                throw ValidationError(label + ": participante inexistente");
            }
            if (!asset.isOnTick(order.priceMinor)) {
                throw ValidationError(label + ": preço fora do incremento mínimo");
            }
            if (order.priceMinor > kMaxMoney || order.originalQty > kMaxQuantity) {
                throw ValidationError(label + ": preço ou quantidade acima do limite");
            }
        }
    }

    if (book.bestBid() && book.bestAsk() && *book.bestBid() >= *book.bestAsk()) {
        throw ValidationError("livro cruzado: melhor compra não é menor que a melhor venda");
    }

    // Invariante central: o reservado em cada carteira é exatamente o que as
    // ordens abertas daquele participante prendem.
    for (const Portfolio& portfolio : portfolios) {
        const Holdings& holdings = portfolio.holdings();
        if (holdings.cashReserved != book.reservedCashOf(portfolio.id()) ||
            holdings.sharesReserved != book.reservedSharesOf(portfolio.id())) {
            throw ValidationError("participante " + std::to_string(portfolio.id()) +
                                  ": reservas não batem com as ordens abertas");
        }
    }

    const Trade* previous = nullptr;
    for (const Trade& trade : trades) {
        const std::string label = "negócio " + std::to_string(trade.id);
        if (trade.id <= 0 || trade.id >= counters.nextTradeId) {
            throw ValidationError(label + ": ID fora do contador");
        }
        if (previous != nullptr && trade.id <= previous->id) {
            throw ValidationError(label + ": IDs dos negócios devem ser estritamente crescentes");
        }
        if (trade.qty <= 0 || trade.qty > kMaxQuantity || !asset.isOnTick(trade.priceMinor) ||
            trade.priceMinor > kMaxMoney) {
            throw ValidationError(label + ": quantidade ou preço inválidos");
        }
        if (trade.aggressorSide != Side::Buy && trade.aggressorSide != Side::Sell) {
            throw ValidationError(label + ": lado agressor inválido");
        }
        if (trade.round < 0 || trade.round > counters.round) {
            throw ValidationError(label + ": rodada inválida");
        }
        if (previous != nullptr && trade.round < previous->round) {
            throw ValidationError(label + ": rodadas dos negócios não podem diminuir");
        }
        if (participantIds.count(trade.buyerId) == 0 || participantIds.count(trade.sellerId) == 0 ||
            trade.buyerId == trade.sellerId) {
            throw ValidationError(label + ": participantes inválidos");
        }
        if (trade.buyOrderId <= 0 || trade.sellOrderId <= 0 ||
            trade.buyOrderId >= counters.nextOrderId || trade.sellOrderId >= counters.nextOrderId) {
            throw ValidationError(label + ": ordens fora do contador");
        }
        if (trade.buyOrderId == trade.sellOrderId) {
            throw ValidationError(label + ": ordem de compra e de venda não podem ser a mesma");
        }
        previous = &trade;
    }

    // Falha cedo se o patrimônio de alguma carteira estourar int64.
    for (const Portfolio& portfolio : portfolios) {
        portfolio.equityAt(markPrice());
    }

    if (trades.empty() != !lastPriceMinor.has_value()) {
        throw ValidationError("último preço inconsistente com o histórico de negócios");
    }
    if (lastPriceMinor && *lastPriceMinor != trades.back().priceMinor) {
        throw ValidationError("último preço difere do último negócio");
    }
}

}  // namespace market
