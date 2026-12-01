#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "AgentProfile.hpp"
#include "Types.hpp"

namespace market {

// Structs que cruzam a fronteira C++ <-> Python. Cada uma corresponde a um
// dict do contrato; o PythonBridge converte nos dois sentidos.

// generate_profile: ajustes opcionais (vazio = usa o valor sorteado).
struct ProfileOverrides {
    std::optional<Bps> buyBiasBps;
    std::optional<Quantity> maxLot;
    std::optional<std::int64_t> intervalRounds;
    std::optional<Bps> priceMarginBps;
};

// suggest_orders: contexto da rodada.
struct RoundContext {
    std::int64_t round = 0;
    std::string ticker;
    Money referencePriceMinor = 0;
    std::optional<Money> lastPriceMinor;
    Money tickSizeMinor = 1;
    std::optional<Money> bestBidMinor;
    std::optional<Money> bestAskMinor;
};

// suggest_orders: cópia dos dados de um agente.
struct AgentSnapshot {
    Id agentId = 0;
    AgentProfile profile;
    Money cashFreeMinor = 0;
    Quantity sharesFree = 0;
};

// suggest_orders: uma sugestão já validada quanto à forma.
struct SuggestedOrder {
    Id agentId = 0;
    Side side = Side::Buy;
    Quantity qty = 0;
    Money priceMinor = 0;
};

// suggest_orders: sugestões bem-formadas e mensagens das malformadas.
struct SuggestionBatch {
    std::vector<SuggestedOrder> orders;
    std::vector<std::string> malformed;
};

// compute_report: cópia dos totais de uma carteira.
struct PortfolioSnapshot {
    Id participantId = 0;
    Money cashTotalMinor = 0;
    Quantity sharesTotal = 0;
    Money initialEquityMinor = 0;
};

struct ParticipantResult {
    Id participantId = 0;
    Money equityMinor = 0;
    Money changeMinor = 0;
};

struct Report {
    Quantity volume = 0;
    std::optional<Money> vwapMinor;
    std::vector<ParticipantResult> participants;
};

}  // namespace market
