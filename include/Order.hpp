#pragma once

#include <cstdint>

#include "Types.hpp"

namespace market {

// Ordem limitada. Só ordens com saldo pendente ficam no livro.
struct Order {
    Id id = 0;
    Id participantId = 0;
    Side side = Side::Buy;
    Money priceMinor = 0;
    Quantity originalQty = 0;
    Quantity remainingQty = 0;
    std::uint64_t sequence = 0;  // ordem de chegada; desempata preços iguais (FIFO)

    Quantity filledQty() const { return originalQty - remainingQty; }
    bool isFilled() const { return remainingQty == 0; }
};

}  // namespace market