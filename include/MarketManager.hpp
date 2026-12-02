#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "MarketState.hpp"
#include "PythonBridge.hpp"
#include "Types.hpp"

// Resultado de processar uma ordem (manual ou de agente).
struct SubmitOutcome {
    Id orderId = 0;  // 0 quando rejeitada antes de virar ordem
    OrderStatus status = OrderStatus::Rejected;
    std::vector<Trade> trades;
    Quantity restingQty = 0;
    Quantity selfTradeCancelledQty = 0;
    std::string rejectReason;
};

// Resumo de uma rodada simulada.
struct RoundSummary {
    std::int64_t round = 0;
    std::int64_t suggested = 0;
    std::int64_t accepted = 0;
    std::vector<Trade> trades;
    std::vector<std::string> rejections;
};

// Núcleo do mercado: regras de negócio, sem leitura nem impressão. Dono do estado e da ponte
// com o Python. Erros esperados de uma ordem viram SubmitOutcome rejeitado; os demais são
// exceções padrão (std::invalid_argument, std::out_of_range, std::overflow_error) ou BridgeError.
class MarketManager {
private:
    // bridge_ antes de state_: uma falha no import do Python estoura cedo.
    PythonBridge bridge_;
    MarketState state_;

    // Liquida cada negócio de `result` nas carteiras do comprador e do vendedor.
    void settleTrades(const Order& incoming, const MatchResult& result);
    // Devolve ao saldo livre o que uma ordem cancelada ou sem execução tinha reservado.
    void releaseReservation(Portfolio& owner, Side side, Quantity qty, Money limitPrice);

public:
    // Inicia o interpretador e importa o pacote `agents` de pythonDir (lança BridgeError).
    explicit MarketManager(const std::string& pythonDir) : bridge_(pythonDir, "agents") {}

    const MarketState& state() const { return state_; }

    // Começa um mercado novo com o ativo dado. Lança std::invalid_argument.
    void setAsset(const AssetConfig& asset);
    // Gera um perfil pelo Python e o valida. Lança std::invalid_argument ou BridgeError.
    AgentProfile generateProfile(AgentStyle style, const ProfileOverrides& overrides, Seed seed);
    // Cadastra um participante (manual se `profile` for nullopt) e devolve seu ID. O patrimônio
    // inicial é caixa + ações x preço atual. Nada muda no estado se lançar.
    Id registerParticipant(const std::string& name, Money cash, Quantity shares,
                           const std::optional<AgentProfile>& profile);
    // Reserva, casa, liquida e trata autonegociação. Entrada inválida ou saldo insuficiente
    // devolve status Rejected com o motivo, sem alterar o estado.
    SubmitOutcome processOrder(Id participantId, Side side, Quantity qty, Money limitPrice);
    // Cancela uma ordem do próprio participante e libera a reserva. Lança std::out_of_range
    // se o participante ou a ordem não existirem e std::invalid_argument se a ordem for de outro.
    Order cancelOwnOrder(Id participantId, Id orderId);
    // Executa uma rodada: pede ordens aos agentes (Python) e as processa em sequência. Falha
    // global da ponte desfaz a rodada e relança BridgeError; sugestões malformadas ou
    // rejeitadas entram em `rejections`. Lança std::invalid_argument se a semente for inválida.
    RoundSummary runRound(Seed seed);
    // Relatório de todos os participantes ao preço de mercado atual (via Python).
    Report report();

    // Substitui o estado depois de validá-lo. Lança std::invalid_argument.
    void replaceState(MarketState state);
    // Persistência em TXT (ver StateFile.hpp). Carregar só substitui o estado se o arquivo for válido.
    void saveToFile(const std::string& path) const;
    void loadFromFile(const std::string& path);
};
