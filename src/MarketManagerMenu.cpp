// Menu do MarketManager: lê com as funções de ConsoleInput, chama o núcleo e imprime.
#include <algorithm>
#include <iomanip>
#include <ostream>

#include "ConsoleInput.hpp"
#include "Errors.hpp"
#include "MarketManager.hpp"

namespace {

constexpr std::size_t kMaxNameLength = 40;
constexpr std::int64_t kMaxRounds = 100'000;
const std::string kDefaultStatePath = "estado.txt";

std::string optionalMoney(const std::optional<Money>& value) {
    return value ? formatMoney(*value) : "-";
}

}  // namespace

void MarketManager::run() {
    out_ << "=== Simulador de Mercado - EEL670 ===\n";
    try {
        configureAsset();
        running_ = true;
        while (running_) {
            printMenu();
            const std::int64_t option = readInt(in_, out_, "Opção: ", 0, 8);
            try {
                dispatch(option);
            } catch (const InputClosedError&) {
                throw;  // sai do loop
            } catch (const std::exception& error) {
                out_ << "Erro: " << error.what() << '\n';  // o menu continua
            }
        }
    } catch (const InputClosedError&) {
        out_ << "Entrada encerrada. Saindo sem salvar.\n";
    }
}

void MarketManager::configureAsset() {
    out_ << "\nConfiguração do ativo\n";
    while (true) {
        AssetConfig asset;
        asset.ticker = toUpper(readNonEmpty(in_, out_, "Ticker: ", 12));
        asset.referencePriceMinor = readMoney(in_, out_, "Preço de referência (R$): ", 1, kMaxMoney);
        asset.tickSizeMinor = readMoney(in_, out_, "Incremento mínimo (R$): ", 1, kMaxMoney);
        try {
            setAsset(asset);
            out_ << "Ativo " << asset.ticker << " a " << formatMoney(asset.referencePriceMinor)
                 << ", tick " << formatMoney(asset.tickSizeMinor) << ".\n";
            return;
        } catch (const std::invalid_argument& error) {
            out_ << "  ! " << error.what() << ". Tente de novo.\n";
        }
    }
}

void MarketManager::printMenu() const {
    out_ << "\n[" << state_.asset.ticker << " | rodada " << state_.round << " | último "
         << formatMoney(state_.markPrice()) << "]\n"
         << "1 Cadastrar participante   2 Consultar livro      3 Consultar carteira\n"
         << "4 Submeter ordem           5 Cancelar ordem       6 Executar N rodadas\n"
         << "7 Consultar resultado      8 Carregar estado TXT  0 Salvar e encerrar\n";
}

void MarketManager::dispatch(std::int64_t option) {
    switch (option) {
        case 1: registerParticipant(); break;
        case 2: showBook(); break;
        case 3: showPortfolio(); break;
        case 4: submitOrder(); break;
        case 5: cancelOrder(); break;
        case 6: runRounds(); break;
        case 7: showReport(); break;
        case 8: loadStateFromMenu(); break;
        case 0: saveAndExit(); break;
        default: break;
    }
}

// [1]
void MarketManager::registerParticipant() {
    const std::string name = readNonEmpty(in_, out_, "Nome: ", kMaxNameLength);
    const Money cash = readMoney(in_, out_, "Caixa inicial (R$): ", 0, kMaxMoney);
    const Quantity shares = readInt(in_, out_, "Ações iniciais: ", 0, kMaxQuantity);
    const bool isAgent = readInt(in_, out_, "Tipo (1 = manual, 2 = agente): ", 1, 2) == 2;
    std::optional<AgentProfile> profile;
    if (isAgent) {
        const AgentStyle style =
            readStyle(in_, out_, "Estilo (1 conservador, 2 moderado, 3 agressivo): ");
        const Seed seed = readInt(in_, out_, "Semente: ", 0, kMaxSeed);
        ProfileOverrides overrides;
        if (readYesNo(in_, out_, "Ajustar parâmetros manualmente? (s/n): ")) {
            out_ << "  (deixe vazio para manter o valor sorteado)\n";
            overrides.buyBiasBps = readOptionalInt(in_, out_, "  buy_bias_bps (0-10000): ", 0, 10000);
            overrides.maxLot = readOptionalInt(in_, out_, "  max_lot (1-100): ", 1, 100);
            overrides.intervalRounds =
                readOptionalInt(in_, out_, "  interval_rounds (1-100): ", 1, 100);
            overrides.priceMarginBps =
                readOptionalInt(in_, out_, "  price_margin_bps (0-1000): ", 0, 1000);
        }
        profile = generateProfile(style, overrides, seed);  // BridgeError aborta o cadastro
    }
    const Id id = registerParticipant(name, cash, shares, profile);
    out_ << "Participante cadastrado com ID " << id << ".\n";
    printPortfolio(state_.requirePortfolio(id));
}

// [2]
void MarketManager::showBook() const {
    const auto printSide = [this](const std::string& title, const std::vector<Order>& orders) {
        out_ << title << '\n';
        if (orders.empty()) {
            out_ << "  (vazio)\n";
            return;
        }
        out_ << "  " << std::left << std::setw(8) << "Ordem" << std::setw(8) << "Part."
             << std::setw(16) << "Preço" << std::setw(10) << "Pendente" << "Chegada\n";
        for (const Order& order : orders) {
            out_ << "  " << std::setw(8) << order.id << std::setw(8) << order.participantId
                 << std::setw(16) << formatMoney(order.priceMinor) << std::setw(10)
                 << order.remainingQty << order.sequence << '\n';
        }
        out_ << std::right;
    };
    out_ << "\nLivro de " << state_.asset.ticker << '\n';
    printSide("Compras (maior preço primeiro):", state_.book.bids());
    printSide("Vendas (menor preço primeiro):", state_.book.asks());
    out_ << "Melhor compra: " << optionalMoney(state_.book.bestBid())
         << " | Melhor venda: " << optionalMoney(state_.book.bestAsk())
         << " | Spread: " << optionalMoney(state_.book.spread()) << '\n';
}

// [3]
void MarketManager::showPortfolio() {
    const Id id = readInt(in_, out_, "ID do participante: ", 1, kMaxQuantity);
    printPortfolio(state_.requirePortfolio(id));
}

// [4]
void MarketManager::submitOrder() {
    const Id participantId = readInt(in_, out_, "ID do participante: ", 1, kMaxQuantity);
    state_.requirePortfolio(participantId);  // falha cedo, antes de perguntar o resto
    const Side side = readSide(in_, out_, "Lado (BUY/SELL): ");
    const Quantity qty = readInt(in_, out_, "Quantidade: ", 1, kMaxQuantity);
    const Money price = readMoney(in_, out_, "Preço limite (R$): ", 1, kMaxMoney);
    printOutcome(processOrder(participantId, side, qty, price));
}

// [5]
void MarketManager::cancelOrder() {
    const Id participantId = readInt(in_, out_, "ID do participante: ", 1, kMaxQuantity);
    const Id orderId = readInt(in_, out_, "ID da ordem: ", 1, kMaxQuantity);
    const Order removed = cancelOwnOrder(participantId, orderId);
    out_ << "Ordem " << removed.id << " cancelada: " << removed.remainingQty
         << " pendentes. Liberado: ";
    if (removed.side == Side::Buy) {
        out_ << formatMoney(checkedMul(removed.priceMinor, removed.remainingQty)) << " em caixa.\n";
    } else {
        out_ << removed.remainingQty << " ações.\n";
    }
}

// [6]
void MarketManager::runRounds() {
    const std::int64_t rounds = readInt(in_, out_, "Número de rodadas: ", 1, kMaxRounds);
    const Seed seed = readInt(in_, out_, "Semente: ", 0, kMaxSeed);
    const bool hasAgent = std::any_of(state_.portfolios.begin(), state_.portfolios.end(),
                                      [](const Portfolio& portfolio) { return portfolio.isAgent(); });
    if (!hasAgent) {
        out_ << "Aviso: nenhum agente cadastrado; as rodadas não gerarão ordens.\n";
    }
    std::int64_t trades = 0;
    std::int64_t rejections = 0;
    for (std::int64_t i = 0; i < rounds; ++i) {
        RoundSummary summary;
        try {
            summary = runRound(seed);
        } catch (const std::exception& error) {
            out_ << "Rodada " << state_.round + 1 << " abortada: " << error.what() << '\n'
                 << "Rodadas concluídas antes da falha foram mantidas.\n";
            break;
        }
        trades += static_cast<std::int64_t>(summary.trades.size());
        rejections += static_cast<std::int64_t>(summary.rejections.size());
        if (!summary.trades.empty() || !summary.rejections.empty()) {
            out_ << "Rodada " << summary.round << ": " << summary.suggested << " sugeridas, "
                 << summary.accepted << " aceitas, " << summary.trades.size() << " negócios\n";
            for (const std::string& reason : summary.rejections) {
                out_ << "  rejeitada - " << reason << '\n';
            }
        }
    }
    out_ << "Total: " << trades << " negócios, " << rejections << " rejeições. Último preço: "
         << formatMoney(state_.markPrice()) << ".\n";
}

// [7]
void MarketManager::showReport() {
    const Report result = report();
    out_ << "\nResultado da sessão\n"
         << "Volume: " << result.volume << " ações | VWAP: " << optionalMoney(result.vwapMinor)
         << " | Preço de avaliação: " << formatMoney(state_.markPrice()) << '\n'
         << std::left << std::setw(6) << "ID" << std::setw(22) << "Nome" << std::setw(22)
         << "Patrimônio" << "Variação\n";
    for (const ParticipantResult& entry : result.participants) {
        out_ << std::setw(6) << entry.participantId << std::setw(22)
             << state_.requirePortfolio(entry.participantId).name().substr(0, 20) << std::setw(22)
             << formatMoney(entry.equityMinor) << formatMoney(entry.changeMinor) << '\n';
    }
    out_ << std::right << "Histórico de negócios (" << state_.trades.size() << "):\n";
    for (const Trade& trade : state_.trades) {
        printTrade(trade);
    }
}

// [8]
void MarketManager::loadStateFromMenu() {
    const std::string path =
        readWithDefault(in_, out_, "Arquivo [" + kDefaultStatePath + "]: ", kDefaultStatePath);
    loadFromFile(path);  // falha aqui não toca no estado atual
    out_ << "Estado carregado: " << state_.asset.ticker << ", rodada " << state_.round << ", "
         << state_.portfolios.size() << " participantes, "
         << state_.book.bids().size() + state_.book.asks().size() << " ordens abertas, "
         << state_.trades.size() << " negócios.\n";
}

// [0]
void MarketManager::saveAndExit() {
    const std::string path =
        readWithDefault(in_, out_, "Arquivo [" + kDefaultStatePath + "]: ", kDefaultStatePath);
    saveToFile(path);  // falha lança e o menu continua
    out_ << "Estado salvo em " << path << ". Até mais!\n";
    running_ = false;
}

// -----------------------------------------------------------------------------
// Impressão
// -----------------------------------------------------------------------------
void MarketManager::printOutcome(const SubmitOutcome& outcome) const {
    if (outcome.status == OrderStatus::Rejected) {
        out_ << "Ordem rejeitada: " << outcome.rejectReason << '\n';
        return;
    }
    out_ << "Ordem " << outcome.orderId << ": " << toString(outcome.status) << '\n';
    for (const Trade& trade : outcome.trades) {
        printTrade(trade);
    }
    if (outcome.restingQty > 0) {
        out_ << "  " << outcome.restingQty << " ações ficaram no livro.\n";
    }
    if (outcome.selfTradeCancelledQty > 0) {
        out_ << "  " << outcome.selfTradeCancelledQty
             << " ações canceladas: o topo do livro era do próprio participante.\n";
    }
}

void MarketManager::printTrade(const Trade& trade) const {
    out_ << "  #" << trade.id << " rodada " << trade.round << ": " << trade.qty << " a "
         << formatMoney(trade.priceMinor) << " (comprador " << trade.buyerId << ", vendedor "
         << trade.sellerId << ", agressor " << toString(trade.aggressorSide) << ")\n";
}

void MarketManager::printPortfolio(const Portfolio& portfolio) const {
    const Holdings& holdings = portfolio.holdings();
    out_ << "Participante " << portfolio.id() << " - " << portfolio.name() << " ("
         << (portfolio.isAgent() ? "agente" : "manual") << ")\n"
         << "  Caixa livre: " << formatMoney(holdings.cashFree)
         << " | reservado: " << formatMoney(holdings.cashReserved) << '\n'
         << "  Ações livres: " << holdings.sharesFree << " | reservadas: " << holdings.sharesReserved
         << '\n'
         << "  Patrimônio a " << formatMoney(state_.markPrice()) << ": "
         << formatMoney(portfolio.equityAt(state_.markPrice())) << " (inicial "
         << formatMoney(portfolio.initialEquity()) << ")\n";
    if (portfolio.isAgent()) {
        printProfile(portfolio.profile());
    }
}

void MarketManager::printProfile(const AgentProfile& profile) const {
    out_ << "  Perfil " << toString(profile.style) << " (semente " << profile.seed
         << "): viés de compra " << profile.buyBiasBps << " bps, lote máx. " << profile.maxLot
         << ", atua a cada " << profile.intervalRounds << " rodada(s), margem "
         << profile.priceMarginBps << " bps\n";
}
