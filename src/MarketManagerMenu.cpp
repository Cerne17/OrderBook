/*
Menu do MarketManager: entrada e saída, sem regras de negócio.

Lê os dados com as funções de ConsoleInput, chama o núcleo e imprime os resultados. Um
erro em uma opção é mostrado na tela e o menu continua.
*/

#include <algorithm>
#include <iomanip>
#include <iostream>

#include "ConsoleInput.hpp"
#include "Errors.hpp"
#include "MarketManager.hpp"
#include "StateFile.hpp"

namespace
{

    constexpr std::size_t kMaxNameLength = 40;
    constexpr std::int64_t kMaxRounds = 100'000;
    const std::string kDefaultStatePath = "estado.txt";

    std::string optionalMoney(const std::optional<Money> &value)
    {
        return value ? formatMoney(*value) : "-";
    }

} // namespace

void MarketManager::run()
{
    std::cout << "=== Simulador de Mercado - EEL670 ===\n";
    try
    {
        configureAsset();
        running_ = true;
        while (running_)
        {
            printMenu();
            const std::int64_t option = readInt("Opção: ", 0, 8);
            try
            {
                dispatch(option);
            }
            catch (const InputClosedError &)
            {
                throw; // sai do loop (entrada encerrada)
            }
            catch (const std::exception &error)
            {
                std::cout << "Erro: " << error.what() << '\n'; // o menu continua (valor errado)
            }
        }
    }
    catch (const InputClosedError &)
    {
        std::cout << "Entrada encerrada. Saindo sem salvar.\n";
    }
}

void MarketManager::configureAsset()
{
    std::cout << "\nConfiguração do ativo\n";
    while (true)
    {
        AssetConfig asset;
        asset.ticker = toUpper(readNonEmpty("Ticker: ", 12));
        asset.referencePriceMinor = readMoney("Preço de referência (R$): ", 1, kMaxMoney);
        asset.tickSizeMinor = readMoney("Incremento mínimo (R$): ", 1, kMaxMoney);
        try
        {
            setAsset(asset);
            std::cout << "Ativo " << asset.ticker << " a " << formatMoney(asset.referencePriceMinor)
                      << ", tick " << formatMoney(asset.tickSizeMinor) << ".\n";
            return;
        }
        catch (const std::invalid_argument &error)
        {
            std::cout << "  ! " << error.what() << ". Tente de novo.\n";
        }
    }
}

void MarketManager::printMenu() const
{
    std::cout << "\n[" << state_.asset.ticker << " | rodada " << state_.round << " | último "
              << formatMoney(state_.markPrice()) << "]\n"
              << "1 Cadastrar participante   2 Consultar livro      3 Consultar carteira\n"
              << "4 Submeter ordem           5 Cancelar ordem       6 Executar N rodadas\n"
              << "7 Consultar resultado      8 Carregar estado TXT  0 Salvar e encerrar\n";
}

void MarketManager::dispatch(std::int64_t option)
{
    switch (option)
    {
    case 1:
        registerParticipant();
        break;
    case 2:
        showBook();
        break;
    case 3:
        showPortfolio();
        break;
    case 4:
        submitOrder();
        break;
    case 5:
        cancelOrder();
        break;
    case 6:
        runRounds();
        break;
    case 7:
        showReport();
        break;
    case 8:
        loadStateFromMenu();
        break;
    case 0:
        saveAndExit();
        break;
    default:
        break;
    }
}

// [1] Cadastrar participante
void MarketManager::registerParticipant()
{
    const std::string name = readNonEmpty("Nome: ", kMaxNameLength);
    const Money cash = readMoney("Caixa inicial (R$): ", 0, kMaxMoney);
    const Quantity shares = readInt("Ações iniciais: ", 0, kMaxQuantity);
    const bool isAgent = readInt("Tipo (1 = manual, 2 = agente): ", 1, 2) == 2;
    std::optional<AgentProfile> profile;
    if (isAgent)
    {
        const AgentStyle style = readStyle("Estilo (1 conservador, 2 moderado, 3 agressivo): ");
        const Seed seed = readInt("Semente: ", 0, kMaxSeed);
        ProfileOverrides overrides;
        std::cout << "  (deixe vazio para manter o valor sorteado)\n";
        overrides.buyBiasBps = readOptionalInt("  buy_bias_bps (0-10000): ", 0, 10000);
        overrides.maxLot = readOptionalInt("  max_lot (1-100): ", 1, 100);
        overrides.intervalRounds = readOptionalInt("  interval_rounds (1-100): ", 1, 100);
        overrides.priceMarginBps = readOptionalInt("  price_margin_bps (0-1000): ", 0, 1000);
        profile = bridge_.generateProfile(style, overrides, seed); // BridgeError aborta o cadastro
    }
    const Id id = registerParticipant(name, cash, shares, profile);
    std::cout << "Participante cadastrado com ID " << id << ".\n";
    printPortfolio(state_.requirePortfolio(id));
}

// [2] Consultar livro
void MarketManager::showBook() const
{
    const auto printSide = [](const std::string &title, const std::vector<Order> &orders)
    {
        std::cout << title << '\n';
        if (orders.empty())
        {
            std::cout << "  (vazio)\n";
            return;
        }
        std::cout << "  " << std::left << std::setw(8) << "Ordem" << std::setw(8) << "Part."
                  << std::setw(16) << "Preço" << std::setw(10) << "Pendente" << "Chegada\n";
        for (const Order &order : orders)
        {
            std::cout << "  " << std::setw(8) << order.id << std::setw(8) << order.participantId
                      << std::setw(16) << formatMoney(order.priceMinor) << std::setw(10)
                      << order.remainingQty << order.sequence << '\n';
        }
        std::cout << std::right;
    };
    std::cout << "\nLivro de " << state_.asset.ticker << '\n';
    printSide("Compras (maior preço primeiro):", state_.book.bids());
    printSide("Vendas (menor preço primeiro):", state_.book.asks());
    std::cout << "Melhor compra: " << optionalMoney(state_.book.bestBid())
              << " | Melhor venda: " << optionalMoney(state_.book.bestAsk())
              << " | Spread: " << optionalMoney(state_.book.spread()) << '\n';
}

// [3] Consultar carteira
void MarketManager::showPortfolio()
{
    const Id id = readInt("ID do participante: ", 1, kMaxQuantity);
    printPortfolio(state_.requirePortfolio(id));
}

// [4] Submeter ordem
void MarketManager::submitOrder()
{
    const Id participantId = readInt("ID do participante: ", 1, kMaxQuantity);
    state_.requirePortfolio(participantId); // falha cedo, antes de perguntar o resto
    const Side side = readSide("Lado (BUY/SELL): ");
    const Quantity qty = readInt("Quantidade: ", 1, kMaxQuantity);
    const Money price = readMoney("Preço limite (R$): ", 1, kMaxMoney);
    printOutcome(processOrder(participantId, side, qty, price));
}

// [5] Cancelar ordem
void MarketManager::cancelOrder()
{
    const Id participantId = readInt("ID do participante: ", 1, kMaxQuantity);
    const Id orderId = readInt("ID da ordem: ", 1, kMaxQuantity);
    const Order removed = cancelOwnOrder(participantId, orderId);
    std::cout << "Ordem " << removed.id << " cancelada: " << removed.remainingQty
              << " pendentes. Liberado: ";
    if (removed.side == Side::Buy)
    {
        std::cout << formatMoney(checkedMul(removed.priceMinor, removed.remainingQty)) << " em caixa.\n";
    }
    else
    {
        std::cout << removed.remainingQty << " ações.\n";
    }
}

// [6] Executar N rodadas
void MarketManager::runRounds()
{
    const std::int64_t rounds = readInt("Número de rodadas: ", 1, kMaxRounds);
    const Seed seed = readInt("Semente: ", 0, kMaxSeed);
    const bool hasAgent = std::any_of(state_.portfolios.begin(), state_.portfolios.end(),
                                      [](const Portfolio &portfolio)
                                      { return portfolio.isAgent(); });
    if (!hasAgent)
    {
        std::cout << "Aviso: nenhum agente cadastrado; as rodadas não gerarão ordens.\n";
    }
    std::int64_t trades = 0;
    std::int64_t rejections = 0;
    for (std::int64_t i = 0; i < rounds; ++i)
    {
        RoundSummary summary;
        try
        {
            summary = runRound(seed);
        }
        catch (const std::exception &error)
        {
            std::cout << "Rodada " << state_.round + 1 << " abortada: " << error.what() << '\n'
                      << "Rodadas concluídas antes da falha foram mantidas.\n";
            break;
        }
        trades += summary.tradeCount;
        rejections += static_cast<std::int64_t>(summary.rejections.size());
        if (summary.tradeCount > 0 || !summary.rejections.empty())
        {
            std::cout << "Rodada " << summary.round << ": " << summary.suggested << " sugeridas, "
                      << summary.accepted << " aceitas, " << summary.tradeCount << " negócios\n";
            for (const std::string &reason : summary.rejections)
            {
                std::cout << "  rejeitada - " << reason << '\n';
            }
        }
    }
    std::cout << "Total: " << trades << " negócios, " << rejections << " rejeições. Último preço: "
              << formatMoney(state_.markPrice()) << ".\n";
}

// [7] Consultar resultado
void MarketManager::showReport()
{
    const Report result = bridge_.computeReport(state_);
    std::cout << "\nResultado da sessão\n"
              << "Volume: " << result.volume << " ações | VWAP: " << optionalMoney(result.vwapMinor)
              << " | Preço de avaliação: " << formatMoney(state_.markPrice()) << '\n'
              << std::left << std::setw(6) << "ID" << std::setw(22) << "Nome" << std::setw(22)
              << "Patrimônio" << "Variação\n";
    for (const ParticipantResult &entry : result.participants)
    {
        std::cout << std::setw(6) << entry.participantId << std::setw(22)
                  << state_.requirePortfolio(entry.participantId).name().substr(0, 20) << std::setw(22)
                  << formatMoney(entry.equityMinor) << formatMoney(entry.changeMinor) << '\n';
    }
    std::cout << std::right << "Histórico de negócios (" << state_.trades.size() << "):\n";
    for (const Trade &trade : state_.trades)
    {
        printTrade(trade);
    }
}

// [8] Carregar estado TXT
void MarketManager::loadStateFromMenu()
{
    const std::string path =
        readWithDefault("Arquivo [" + kDefaultStatePath + "]: ", kDefaultStatePath);
    state_ = loadState(path); // falha aqui não toca no estado atual
    std::cout << "Estado carregado: " << state_.asset.ticker << ", rodada " << state_.round << ", "
              << state_.portfolios.size() << " participantes, "
              << state_.book.bids().size() + state_.book.asks().size() << " ordens abertas, "
              << state_.trades.size() << " negócios.\n";
}

// [0] Sair
void MarketManager::saveAndExit()
{
    const std::string path =
        readWithDefault("Arquivo [" + kDefaultStatePath + "]: ", kDefaultStatePath);
    saveState(state_, path); // falha lança e o menu continua
    std::cout << "Estado salvo em " << path << ". Até mais!\n";
    running_ = false;
}

// -----------------------------------------------------------------------------
// Impressão
// -----------------------------------------------------------------------------
void MarketManager::printOutcome(const MatchResult &outcome) const
{
    std::cout << "Ordem " << outcome.orderId << ": " << toString(outcome.status()) << '\n';
    for (const Trade &trade : outcome.trades)
    {
        printTrade(trade);
    }
    if (outcome.restingQty > 0)
    {
        std::cout << "  " << outcome.restingQty << " ações ficaram no livro.\n";
    }
    if (outcome.selfTradeCancelledQty > 0)
    {
        std::cout << "  " << outcome.selfTradeCancelledQty
                  << " ações canceladas: o topo do livro era do próprio participante.\n";
    }
}

void MarketManager::printTrade(const Trade &trade) const
{
    std::cout << "  #" << trade.id << " rodada " << trade.round << ": " << trade.qty << " a "
              << formatMoney(trade.priceMinor) << " (comprador " << trade.buyerId << ", vendedor "
              << trade.sellerId << ", agressor " << toString(trade.aggressorSide) << ")\n";
}

void MarketManager::printPortfolio(const Portfolio &portfolio) const
{
    const Holdings &holdings = portfolio.holdings();
    std::cout << "Participante " << portfolio.id() << " - " << portfolio.name() << " ("
              << (portfolio.isAgent() ? "agente" : "manual") << ")\n"
              << "  Caixa livre: " << formatMoney(holdings.cashFree)
              << " | reservado: " << formatMoney(holdings.cashReserved) << '\n'
              << "  Ações livres: " << holdings.sharesFree << " | reservadas: " << holdings.sharesReserved
              << '\n'
              << "  Patrimônio a " << formatMoney(state_.markPrice()) << ": "
              << formatMoney(portfolio.equityAt(state_.markPrice())) << " (inicial "
              << formatMoney(portfolio.initialEquity()) << ")\n";
    if (portfolio.isAgent())
    {
        printProfile(portfolio.profile());
    }
}

void MarketManager::printProfile(const AgentProfile &profile) const
{
    std::cout << "  Perfil " << toString(profile.style) << " (semente " << profile.seed
              << "): viés de compra " << profile.buyBiasBps << " bps, lote máx. " << profile.maxLot
              << ", atua a cada " << profile.intervalRounds << " rodada(s), margem "
              << profile.priceMarginBps << " bps\n";
}
