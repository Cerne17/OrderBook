#include "OrderBook.hpp"

#include <algorithm>
#include <set>
#include <stdexcept>
#include <string>

bool OrderBook::hasPriority(const Order& a, const Order& b) {
    if (a.priceMinor != b.priceMinor) {
        return a.side == Side::Buy ? a.priceMinor > b.priceMinor : a.priceMinor < b.priceMinor;
    }
    return a.sequence < b.sequence;
}

bool OrderBook::crosses(const Order& incoming, const Order& resting) {
    return incoming.side == Side::Buy ? incoming.priceMinor >= resting.priceMinor
                                      : incoming.priceMinor <= resting.priceMinor;
}

std::vector<Order>& OrderBook::sideOf(Side side) {
    return side == Side::Buy ? bids_ : asks_;
}

std::vector<Order>& OrderBook::oppositeOf(Side side) {
    return side == Side::Buy ? asks_ : bids_;
}

void OrderBook::insert(Order order) {
    std::vector<Order>& book = sideOf(order.side);
    // upper_bound: depois de todas as ordens com prioridade maior ou igual,
    // o que preserva o FIFO entre ordens de mesmo preço.
    const auto position = std::upper_bound(book.begin(), book.end(), order, hasPriority);
    book.insert(position, order);
}

Trade OrderBook::makeTrade(const Order& incoming, const Order& resting, Quantity qty,
                           std::int64_t round, Id tradeId) {
    const bool incomingBuys = incoming.side == Side::Buy;
    const Order& buy = incomingBuys ? incoming : resting;
    const Order& sell = incomingBuys ? resting : incoming;
    return Trade{tradeId,          round,       buy.id, sell.id, buy.participantId,
                 sell.participantId, incoming.side, qty, resting.priceMinor};
}

MatchResult OrderBook::submit(Order incoming, std::int64_t round, Id& nextTradeId) {
    if (incoming.originalQty <= 0 || incoming.remainingQty != incoming.originalQty) {
        throw std::invalid_argument("ordem nova deve ter quantidade positiva e sem execuções");
    }
    if (incoming.priceMinor <= 0) {
        throw std::invalid_argument("preço da ordem deve ser positivo");
    }
    if (contains(incoming.id)) {
        throw std::invalid_argument("ordem " + std::to_string(incoming.id) + " já está no livro");
    }

    incoming.sequence = nextSequence_++;
    std::vector<Order>& opposite = oppositeOf(incoming.side);
    MatchResult result;

    while (incoming.remainingQty > 0 && !opposite.empty() && crosses(incoming, opposite.front())) {
        Order& resting = opposite.front();
        if (resting.participantId == incoming.participantId) {
            result.selfTradeCancelledQty = incoming.remainingQty;
            incoming.remainingQty = 0;
            break;
        }
        const Quantity qty = std::min(incoming.remainingQty, resting.remainingQty);
        result.trades.push_back(makeTrade(incoming, resting, qty, round, nextTradeId++));
        incoming.remainingQty -= qty;
        resting.remainingQty -= qty;
        if (resting.isFilled()) {
            opposite.erase(opposite.begin());
        }
    }

    if (incoming.remainingQty > 0) {
        result.restingQty = incoming.remainingQty;
        insert(incoming);
    }
    return result;
}

Order OrderBook::cancel(Id orderId) {
    for (std::vector<Order>* book : {&bids_, &asks_}) {
        const auto it = std::find_if(book->begin(), book->end(),
                                     [orderId](const Order& order) { return order.id == orderId; });
        if (it != book->end()) {
            Order removed = *it;
            book->erase(it);
            return removed;
        }
    }
    throw std::out_of_range("ordem aberta " + std::to_string(orderId) + " não encontrada");
}

const Order* OrderBook::findOrder(Id orderId) const {
    for (const std::vector<Order>* book : {&bids_, &asks_}) {
        for (const Order& order : *book) {
            if (order.id == orderId) {
                return &order;
            }
        }
    }
    return nullptr;
}

bool OrderBook::contains(Id orderId) const {
    return findOrder(orderId) != nullptr;
}

const Order& OrderBook::find(Id orderId) const {
    const Order* order = findOrder(orderId);
    if (order == nullptr) {
        throw std::out_of_range("ordem aberta " + std::to_string(orderId) + " não encontrada");
    }
    return *order;
}

std::optional<Money> OrderBook::bestBid() const {
    if (bids_.empty()) {
        return std::nullopt;
    }
    return bids_.front().priceMinor;
}

std::optional<Money> OrderBook::bestAsk() const {
    if (asks_.empty()) {
        return std::nullopt;
    }
    return asks_.front().priceMinor;
}

std::optional<Money> OrderBook::spread() const {
    if (bids_.empty() || asks_.empty()) {
        return std::nullopt;
    }
    return asks_.front().priceMinor - bids_.front().priceMinor;
}

Money OrderBook::reservedCashOf(Id participantId) const {
    Money total = 0;
    for (const Order& order : bids_) {
        if (order.participantId == participantId) {
            total = checkedAdd(total, checkedMul(order.priceMinor, order.remainingQty));
        }
    }
    return total;
}

Quantity OrderBook::reservedSharesOf(Id participantId) const {
    Quantity total = 0;
    for (const Order& order : asks_) {
        if (order.participantId == participantId) {
            total = checkedAdd(total, order.remainingQty);
        }
    }
    return total;
}

void OrderBook::requireConsistent() const {
    if (!bids_.empty() && !asks_.empty() && bids_.front().priceMinor >= asks_.front().priceMinor) {
        throw std::invalid_argument("livro cruzado: melhor compra >= melhor venda");
    }
}

void OrderBook::restore(const std::vector<Order>& orders, std::uint64_t nextSequence) {
    std::set<Id> ids;
    std::set<std::uint64_t> sequences;
    for (const Order& order : orders) {
        const std::string label = "ordem " + std::to_string(order.id);
        if (order.id <= 0 || order.participantId <= 0 || order.priceMinor <= 0) {
            throw std::invalid_argument(label + ": ID, participante e preço devem ser positivos");
        }
        if (order.remainingQty <= 0 || order.remainingQty > order.originalQty) {
            throw std::invalid_argument(label + ": saldo pendente inválido");
        }
        if (order.sequence == 0 || order.sequence >= nextSequence) {
            throw std::invalid_argument(label + ": sequência fora do contador");
        }
        if (!ids.insert(order.id).second || !sequences.insert(order.sequence).second) {
            throw std::invalid_argument(label + ": ID ou sequência repetidos");
        }
    }

    OrderBook rebuilt;
    for (const Order& order : orders) {
        rebuilt.insert(order);
    }
    rebuilt.nextSequence_ = nextSequence;
    rebuilt.requireConsistent();
    *this = std::move(rebuilt);
}

