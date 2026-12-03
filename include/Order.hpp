/*
Ordem limitada de compra ou venda.

Guarda a quantidade original, o saldo pendente e a sequência de chegada, usada pelo
livro para desempatar ordens de mesmo preço.
*/

#pragma once

#include <cstdint>

#include "Types.hpp"

// Ordem limitada. Só ordens com saldo pendente ficam no livro.
struct Order
{
    Id id = 0;
    Id participantId = 0;
    Side side = Side::Buy;
    Money priceMinor = 0;
    Quantity originalQty = 0;
    Quantity remainingQty = 0;
    std::uint64_t sequence = 0; // ordem de chegada; desempata preços iguais (FIFO)

    bool isFilled() const { return remainingQty == 0; }
};
