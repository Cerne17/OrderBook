/*
Ponte entre o C++ e o módulo Python `agents_py`, via pybind11.

Declara as estruturas trocadas com o Python e a classe que mantém o interpretador
embarcado e chama generate_profile, suggest_orders e compute_report.
*/

#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <pybind11/embed.h>

#include "AgentProfile.hpp"
#include "MarketState.hpp"
#include "Types.hpp"

// Estruturas que cruzam a fronteira C++ <-> Python; cada uma corresponde a um dict do contrato.

// generate_profile: ajustes opcionais (vazio = usa o valor sorteado).
struct ProfileOverrides
{
    std::optional<Bps> buyBiasBps;
    std::optional<Quantity> maxLot;
    std::optional<std::int64_t> intervalRounds;
    std::optional<Bps> priceMarginBps;
};

// suggest_orders: uma sugestão já validada quanto à forma.
struct SuggestedOrder
{
    Id agentId = 0;
    Side side = Side::Buy;
    Quantity qty = 0;
    Money priceMinor = 0;
};

// suggest_orders: sugestões bem-formadas e mensagens das malformadas.
struct SuggestionBatch
{
    std::vector<SuggestedOrder> orders;
    std::vector<std::string> malformed;
};

// compute_report: resultado de um participante.
struct ParticipantResult
{
    Id participantId = 0;
    Money equityMinor = 0;
    Money changeMinor = 0;
};

struct Report
{
    Quantity volume = 0;
    std::optional<Money> vwapMinor;
    std::vector<ParticipantResult> participants;
};

// Única porta de entrada para o Python. Monta dicts/listas a partir do estado do mercado,
// chama as três funções do módulo agents_py e valida rigorosamente o retorno.
class PythonBridge
{
private:
    // A ordem importa: membros são destruídos na ordem inversa da declaração,
    // então module_ (um py::object) morre antes de o interpretador finalizar.
    pybind11::scoped_interpreter interpreter_;
    pybind11::module_ module_;

public:
    // Inicia o interpretador, coloca moduleDir no sys.path e importa o módulo.
    // Lança BridgeError se o import falhar.
    PythonBridge(const std::string &moduleDir, const std::string &moduleName);
    PythonBridge(const PythonBridge &other) = delete;
    PythonBridge &operator=(const PythonBridge &other) = delete;

    AgentProfile generateProfile(AgentStyle style, const ProfileOverrides &overrides, Seed seed);
    // Sugere ordens para todos os agentes de `state` na rodada `round`. Falha global (exceção
    // ou retorno que não é lista) lança BridgeError; itens malformados vão para `malformed`.
    SuggestionBatch suggestOrders(const MarketState &state, std::int64_t round, Seed seed);
    // Relatório de todos os participantes de `state`, avaliados ao preço de mercado atual.
    Report computeReport(const MarketState &state);
};
