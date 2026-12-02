#pragma once

#include <cstdint>
#include <iosfwd>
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

// Controlador do mercado: dono do estado, do menu e da ponte com o Python.
// Núcleo (MarketManager.cpp): regras de negócio, sem leitura nem impressão. Erros esperados de uma
// ordem viram SubmitOutcome rejeitado; os demais são exceções padrão (std::invalid_argument,
// std::out_of_range, std::overflow_error) ou BridgeError.
// Menu (MarketManagerMenu.cpp): só E/S, delegando ao núcleo.
class MarketManager {
private:
    // Ordem de declaração = ordem de construção: bridge_ antes de state_ (uma falha no import
    // do Python estoura cedo).
    std::istream& in_;
    std::ostream& out_;
    PythonBridge bridge_;
    MarketState state_;
    bool running_ = false;

    // Menu (MarketManagerMenu.cpp).
    void configureAsset();
    void printMenu() const;
    void dispatch(std::int64_t option);
    void registerParticipant();
    void showBook() const;
    void showPortfolio();
    void submitOrder();
    void cancelOrder();
    void runRounds();
    void showReport();
    void loadStateFromMenu();
    void saveAndExit();
    void printOutcome(const SubmitOutcome& outcome) const;
    void printTrade(const Trade& trade) const;
    void printPortfolio(const Portfolio& portfolio) const;
    void printProfile(const AgentProfile& profile) const;

    // Liquida cada negócio de `result` nas carteiras do comprador e do vendedor.
    void settleTrades(const Order& incoming, const MatchResult& result);
    // Devolve ao saldo livre o que uma ordem cancelada ou sem execução tinha reservado.
    void releaseReservation(Portfolio& owner, Side side, Quantity qty, Money limitPrice);

public:
    // Inicia o interpretador e importa o pacote `agents` de pythonDir (lança BridgeError).
    MarketManager(std::istream& in, std::ostream& out, const std::string& pythonDir)
        : in_(in), out_(out), bridge_(pythonDir, "agents") {}

    // Configura o ativo e roda o menu até a opção 0 ou o fim da entrada.
    void run();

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
