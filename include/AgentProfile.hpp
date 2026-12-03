/*
Perfil de comportamento de um agente automático.

Os parâmetros são sorteados pelo Python (generate_profile) e guardados na carteira do
agente. Aqui ficam os campos e a validação das faixas permitidas.
*/

#pragma once

#include <stdexcept>
#include <string>

#include "Types.hpp"

// Perfil de comportamento de um agente automático.
struct AgentProfile
{
    AgentStyle style = AgentStyle::Moderado;
    Seed seed = 0;
    Bps buyBiasBps = 0;
    Quantity maxLot = 1;
    std::int64_t intervalRounds = 1;
    Bps priceMarginBps = 0;

    // Lança std::invalid_argument se algum campo estiver fora da faixa.
    void validate() const
    {
        requireRange(seed, 0, kMaxSeed, "seed");
        requireRange(buyBiasBps, 0, 10000, "buy_bias_bps");
        requireRange(maxLot, 1, 100, "max_lot");
        requireRange(intervalRounds, 1, 100, "interval_rounds");
        requireRange(priceMarginBps, 0, 1000, "price_margin_bps");
    }

private:
    static void requireRange(std::int64_t value, std::int64_t low, std::int64_t high,
                             const std::string &name)
    {
        if (value < low || value > high)
        {
            throw std::invalid_argument("'" + name + "' fora da faixa [" + std::to_string(low) +
                                        ", " + std::to_string(high) + "]: " +
                                        std::to_string(value));
        }
    }
};
