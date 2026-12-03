/*
Negócio executado entre duas ordens.

Registra as ordens, os participantes, a rodada, a quantidade e o preço. É criado pelo
OrderBook e guardado no histórico do MarketState.
*/

#pragma once

#include <cstdint>

#include "Types.hpp"

// Negócio executado. O preço é sempre o da ordem que já estava no livro.
struct Trade
{
    Id id = 0;
    std::int64_t round = 0;
    Id buyOrderId = 0;
    Id sellOrderId = 0;
    Id buyerId = 0;
    Id sellerId = 0;
    Side aggressorSide = Side::Buy; // lado da ordem entrante (taker)
    Quantity qty = 0;
    Money priceMinor = 0;
};
