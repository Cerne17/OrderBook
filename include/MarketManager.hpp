/*
Gerenciador do mercado, a classe central do programa.

Liga o estado do mercado, o menu e a ponte com o Python. A implementação é dividida em
dois arquivos: MarketManager.cpp (regras) e MarketManagerMenu.cpp (entrada e saída).
*/

#pragma once

#include <optional>

#include "MarketState.hpp"
#include "PythonBridge.hpp"
#include "Types.hpp"

// Resumo de uma rodada simulada.
struct RoundSummary
{
    std::int64_t round = 0;
    std::int64_t suggested = 0;
    std::int64_t accepted = 0;
    std::int64_t tradeCount = 0;
    std::vector<std::string> rejections;
};

// Controlador do mercado: dono do estado, do menu e da ponte com o Python.
// Núcleo (MarketManager.cpp): regras de negócio, sem leitura nem impressão. Erros são
// exceções padrão (std::invalid_argument, std::out_of_range, std::overflow_error) ou BridgeError.
// Menu (MarketManagerMenu.cpp): só E/S, delegando ao núcleo.
class MarketManager
{
private:
    // Ordem de declaração = ordem de construção: bridge_ antes de state_ (uma falha no import
    // do Python estoura cedo).
    PythonBridge bridge_;
    MarketState state_;
    bool running_ = false;

    // Menu (MarketManagerMenu.cpp).
    void configureAsset();
    void printMenu() const;
    void dispatch(std::int64_t option);

    // --------- Opções do menu, cada função ataca uma opção.
    void registerParticipant(); // [1] Cadastrar participante
    void showBook() const;      // [2] Consultar livro
    void showPortfolio();       // [3] Consultar carteira
    void submitOrder();         // [4] Submeter ordem
    void cancelOrder();         // [5] Cancelar ordem
    void runRounds();           // [6] Executar N rodadas
    void showReport();          // [7] Consultar resultado
    void loadStateFromMenu();   // [8] Carregar estado TXT
    void saveAndExit();         // [0] Sair
    // -------------------------------------------------------

    void printOutcome(const MatchResult &outcome) const;
    void printTrade(const Trade &trade) const;
    void printPortfolio(const Portfolio &portfolio) const;
    void printProfile(const AgentProfile &profile) const;

    // Liquida cada negócio de `result` nas carteiras do comprador e do vendedor.
    void settleTrades(const Order &incoming, const MatchResult &result);
    // Devolve ao saldo livre o que uma ordem cancelada ou sem execução tinha reservado.
    void releaseReservation(Portfolio &owner, Side side, Quantity qty, Money limitPrice);

public:
    // Inicia o interpretador e importa o módulo `agents_py` de pythonDir (lança BridgeError).
    explicit MarketManager(const std::string &pythonDir) : bridge_(pythonDir, "agents_py") {}

    // Configura o ativo e roda o menu até a opção 0 ou o fim da entrada.
    void run();

    // Começa um mercado novo com o ativo dado. Lança std::invalid_argument.
    void setAsset(const AssetConfig &asset);

    // Cadastra um participante (manual se `profile` for nullopt) e devolve seu ID. O patrimônio
    // inicial é caixa + ações x preço atual. Nada muda no estado se lançar.
    Id registerParticipant(const std::string &name, Money cash, Quantity shares,
                           const std::optional<AgentProfile> &profile);

    // Reserva, casa, liquida e trata autonegociação. Entrada inválida ou saldo insuficiente
    // lança uma exceção com o motivo, sem alterar o estado.
    MatchResult processOrder(Id participantId, Side side, Quantity qty, Money limitPrice);

    // Cancela uma ordem do próprio participante e libera a reserva. Lança std::out_of_range
    // se o participante ou a ordem não existirem e std::invalid_argument se a ordem for de outro.
    Order cancelOwnOrder(Id participantId, Id orderId);

    // Executa uma rodada: pede ordens aos agentes (Python) e as processa em sequência. Falha
    // global da ponte não avança a rodada e lança BridgeError; sugestões malformadas ou
    // rejeitadas entram em `rejections`.
    RoundSummary runRound(Seed seed);
};
