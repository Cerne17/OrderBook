#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "Order.hpp"
#include "Trade.hpp"
#include "Types.hpp"

// Resultado de submeter uma ordem ao livro.
struct MatchResult {
    std::vector<Trade> trades;
    Quantity restingQty = 0;             // saldo que ficou no livro
    Quantity selfTradeCancelledQty = 0;  // saldo cancelado por autonegociação

    Quantity executedQty() const {
        Quantity total = 0;
        for (const Trade& trade : trades) {
            total += trade.qty;
        }
        return total;
    }

    OrderStatus status() const {
        if (selfTradeCancelledQty > 0) {
            return OrderStatus::SelfTradeCancelled;
        }
        if (restingQty == 0) {
            return OrderStatus::Filled;
        }
        return trades.empty() ? OrderStatus::Open : OrderStatus::PartiallyFilled;
    }
};

// Livro de ofertas com prioridade preço-tempo. Não mexe em carteiras:
// casa ordens e devolve os negócios; quem liquida é o MarketManager.
class OrderBook {
private:
    std::vector<Order> bids_;  // maior preço primeiro; empate por sequência
    std::vector<Order> asks_;  // menor preço primeiro; empate por sequência
    std::uint64_t nextSequence_ = 1;

    static bool hasPriority(const Order& a, const Order& b);
    static bool crosses(const Order& incoming, const Order& resting);
    std::vector<Order>& sideOf(Side side);
    std::vector<Order>& oppositeOf(Side side);
    void insert(Order order);
    static Trade makeTrade(const Order& incoming, const Order& resting, Quantity qty,
                           std::int64_t round, Id tradeId);
    void requireConsistent() const;
    // Procura a ordem aberta nos dois lados; nullptr se não existir.
    const Order* findOrder(Id orderId) const;

public:
    OrderBook() = default;

    // Atribui a sequência, casa contra o lado oposto e insere o saldo restante.
    // Se o topo oposto for do mesmo participante, cancela o saldo restante.
    MatchResult submit(Order incoming, std::int64_t round, Id& nextTradeId);
    // Remove a ordem e devolve como estava. Lança std::out_of_range.
    Order cancel(Id orderId);
    bool contains(Id orderId) const;
    // Lança std::out_of_range.
    const Order& find(Id orderId) const;

    std::optional<Money> bestBid() const;
    std::optional<Money> bestAsk() const;
    std::optional<Money> spread() const;
    const std::vector<Order>& bids() const { return bids_; }
    const std::vector<Order>& asks() const { return asks_; }

    // Soma do que as ordens abertas de um participante deveriam ter reservado.
    Money reservedCashOf(Id participantId) const;
    Quantity reservedSharesOf(Id participantId) const;

    std::uint64_t nextSequence() const { return nextSequence_; }
    // Substitui o conteúdo (carga do TXT), validando sequências e cruzamento.
    void restore(const std::vector<Order>& orders, std::uint64_t nextSequence);
};

