/*
Implementação da gravação e da leitura do estado em TXT.

A gravação usa um arquivo temporário, renomeado ao final. A leitura confere cada campo e
monta um estado novo, validado antes de ser devolvido. O formato está em StateFile.hpp.
*/

#include "StateFile.hpp"

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <vector>

namespace
{

    constexpr std::int64_t kFormatVersion = 2;
    constexpr std::int64_t kMaxRecords = 10'000'000;

    // -----------------------------------------------------------------------------
    // Escrita
    // -----------------------------------------------------------------------------
    void writePortfolio(std::ostream &out, const Portfolio &portfolio)
    {
        const Holdings &holdings = portfolio.holdings();
        // std::quoted escreve "nome com espaços" e escapa aspas internas.
        out << "P " << portfolio.id() << ' ' << std::quoted(portfolio.name()) << ' '
            << (portfolio.isAgent() ? "AGENT" : "MANUAL") << ' ' << holdings.cashFree << ' '
            << holdings.cashReserved << ' ' << holdings.sharesFree << ' ' << holdings.sharesReserved
            << ' ' << portfolio.initialEquity();
        if (portfolio.isAgent())
        {
            const AgentProfile &profile = portfolio.profile();
            out << ' ' << toString(profile.style) << ' ' << profile.seed << ' ' << profile.buyBiasBps
                << ' ' << profile.maxLot << ' ' << profile.intervalRounds << ' '
                << profile.priceMarginBps;
        }
        out << '\n';
    }

    void writeOrder(std::ostream &out, const Order &order)
    {
        out << "O " << order.id << ' ' << order.participantId << ' ' << toString(order.side) << ' '
            << order.priceMinor << ' ' << order.originalQty << ' ' << order.remainingQty << ' '
            << order.sequence << '\n';
    }

    void writeTrade(std::ostream &out, const Trade &trade)
    {
        out << "T " << trade.id << ' ' << trade.round << ' ' << trade.buyOrderId << ' '
            << trade.sellOrderId << ' ' << trade.buyerId << ' ' << trade.sellerId << ' '
            << toString(trade.aggressorSide) << ' ' << trade.qty << ' ' << trade.priceMinor << '\n';
    }

    void writeState(std::ostream &out, const MarketState &state)
    {
        out << "MARKETSIM " << kFormatVersion << '\n';
        out << "ASSET " << state.asset.ticker << ' ' << state.asset.referencePriceMinor << ' '
            << state.asset.tickSizeMinor << '\n';
        out << "COUNTERS " << state.round << ' ' << state.nextParticipantId << ' '
            << state.nextOrderId << ' ' << state.nextTradeId << ' ' << state.lastRoundsSeed << '\n';
        out << "PARTICIPANTS " << state.portfolios.size() << '\n';
        for (const Portfolio &portfolio : state.portfolios)
        {
            writePortfolio(out, portfolio);
        }
        const std::vector<Order> &bids = state.book.bids();
        const std::vector<Order> &asks = state.book.asks();
        out << "ORDERS " << bids.size() + asks.size() << ' ' << state.book.nextSequence() << '\n';
        for (const std::vector<Order> *side : {&bids, &asks})
        {
            for (const Order &order : *side)
            {
                writeOrder(out, order);
            }
        }
        out << "TRADES " << state.trades.size() << '\n';
        for (const Trade &trade : state.trades)
        {
            writeTrade(out, trade);
        }
        out << "END\n";
    }

    // -----------------------------------------------------------------------------
    // Leitura: todo erro de formato vira std::invalid_argument com o nome do campo
    // -----------------------------------------------------------------------------
    [[noreturn]] void fail(const std::string &message)
    {
        throw std::invalid_argument("arquivo de estado inválido: " + message);
    }

    void expectTag(std::istream &in, const std::string &tag)
    {
        std::string found;
        if (!(in >> found) || found != tag)
        {
            fail("esperado '" + tag + "', encontrado '" + found + "'");
        }
    }

    std::int64_t readField(std::istream &in, const std::string &what)
    {
        std::int64_t value = 0;
        if (!(in >> value))
        {
            fail("número inválido em " + what);
        }
        return value;
    }

    std::string readWord(std::istream &in, const std::string &what)
    {
        std::string word;
        if (!(in >> word))
        {
            fail("campo ausente: " + what);
        }
        return word;
    }

    Side readSideField(std::istream &in)
    {
        const std::string word = readWord(in, "lado");
        if (word == "BUY")
        {
            return Side::Buy;
        }
        if (word == "SELL")
        {
            return Side::Sell;
        }
        fail("lado inválido: " + word);
    }

    std::int64_t readCount(std::istream &in, const std::string &what)
    {
        const std::int64_t count = readField(in, what);
        if (count < 0 || count > kMaxRecords)
        {
            fail("quantidade de registros inválida em " + what);
        }
        return count;
    }

    Portfolio readPortfolio(std::istream &in)
    {
        expectTag(in, "P");
        const Id id = readField(in, "ID do participante");
        std::string name;
        if (!(in >> std::quoted(name)))
        {
            fail("nome inválido no participante " + std::to_string(id));
        }
        const std::string type = readWord(in, "tipo do participante");
        Holdings holdings;
        holdings.cashFree = readField(in, "caixa livre");
        holdings.cashReserved = readField(in, "caixa reservado");
        holdings.sharesFree = readField(in, "ações livres");
        holdings.sharesReserved = readField(in, "ações reservadas");
        const Money initialEquity = readField(in, "patrimônio inicial");
        std::optional<AgentProfile> profile;
        if (type == "AGENT")
        {
            AgentProfile agent;
            const std::optional<AgentStyle> style = parseStyle(readWord(in, "estilo"));
            if (!style)
            {
                fail("estilo inválido no participante " + std::to_string(id));
            }
            agent.style = *style;
            agent.seed = readField(in, "semente");
            agent.buyBiasBps = readField(in, "buy_bias_bps");
            agent.maxLot = readField(in, "max_lot");
            agent.intervalRounds = readField(in, "interval_rounds");
            agent.priceMarginBps = readField(in, "price_margin_bps");
            profile = agent;
        }
        else if (type != "MANUAL")
        {
            fail("tipo inválido no participante " + std::to_string(id));
        }
        // O construtor valida saldos e perfil.
        return Portfolio(id, name, holdings, initialEquity, profile);
    }

    Order readOrder(std::istream &in)
    {
        expectTag(in, "O");
        Order order;
        order.id = readField(in, "ID da ordem");
        order.participantId = readField(in, "participante da ordem");
        order.side = readSideField(in);
        order.priceMinor = readField(in, "preço da ordem");
        order.originalQty = readField(in, "quantidade original");
        order.remainingQty = readField(in, "quantidade pendente");
        const std::int64_t sequence = readField(in, "sequência");
        if (sequence <= 0)
        {
            fail("sequência inválida na ordem " + std::to_string(order.id));
        }
        order.sequence = static_cast<std::uint64_t>(sequence);
        return order;
    }

    Trade readTrade(std::istream &in)
    {
        expectTag(in, "T");
        Trade trade;
        trade.id = readField(in, "ID do negócio");
        trade.round = readField(in, "rodada do negócio");
        trade.buyOrderId = readField(in, "ordem de compra");
        trade.sellOrderId = readField(in, "ordem de venda");
        trade.buyerId = readField(in, "comprador");
        trade.sellerId = readField(in, "vendedor");
        trade.aggressorSide = readSideField(in);
        trade.qty = readField(in, "quantidade do negócio");
        trade.priceMinor = readField(in, "preço do negócio");
        return trade;
    }

    // Lê o arquivo inteiro para um MarketState novo (ainda sem validate()).
    MarketState readState(std::istream &in)
    {
        MarketState state;
        expectTag(in, "MARKETSIM");
        if (readField(in, "versão") != kFormatVersion)
        {
            fail("versão de formato não suportada");
        }

        expectTag(in, "ASSET");
        state.asset.ticker = readWord(in, "ticker");
        state.asset.referencePriceMinor = readField(in, "preço de referência");
        state.asset.tickSizeMinor = readField(in, "incremento mínimo");

        expectTag(in, "COUNTERS");
        state.round = readField(in, "rodada");
        state.nextParticipantId = readField(in, "próximo participante");
        state.nextOrderId = readField(in, "próxima ordem");
        state.nextTradeId = readField(in, "próximo negócio");
        state.lastRoundsSeed = readField(in, "última semente");

        expectTag(in, "PARTICIPANTS");
        const std::int64_t participantCount = readCount(in, "PARTICIPANTS");
        for (std::int64_t i = 0; i < participantCount; ++i)
        {
            state.portfolios.push_back(readPortfolio(in));
        }

        expectTag(in, "ORDERS");
        const std::int64_t orderCount = readCount(in, "ORDERS");
        const std::int64_t nextSequence = readField(in, "próxima sequência");
        if (nextSequence < 1)
        {
            fail("próxima sequência inválida");
        }
        std::vector<Order> orders;
        for (std::int64_t i = 0; i < orderCount; ++i)
        {
            orders.push_back(readOrder(in));
        }
        state.book.restore(orders, static_cast<std::uint64_t>(nextSequence));

        expectTag(in, "TRADES");
        const std::int64_t tradeCount = readCount(in, "TRADES");
        for (std::int64_t i = 0; i < tradeCount; ++i)
        {
            state.trades.push_back(readTrade(in));
        }

        expectTag(in, "END");
        if (!(in >> std::ws).eof())
        {
            fail("conteúdo extra depois de END");
        }
        return state;
    }

} // namespace

void saveState(const MarketState &state, const std::string &path)
{
    const std::string temporary = path + ".tmp";
    {
        std::ofstream out(temporary, std::ios::trunc);
        if (!out)
        {
            throw std::runtime_error("não foi possível criar " + temporary);
        }
        writeState(out, state);
        out.flush();
        if (!out)
        {
            out.close();
            std::remove(temporary.c_str());
            throw std::runtime_error("falha de escrita em " + temporary);
        }
    } // fecha o arquivo antes de renomear
    // rename no mesmo sistema de arquivos substitui o destino de forma atômica.
    if (std::rename(temporary.c_str(), path.c_str()) != 0)
    {
        std::remove(temporary.c_str());
        throw std::runtime_error("não foi possível substituir " + path);
    }
}

MarketState loadState(const std::string &path)
{
    std::ifstream in(path);
    if (!in)
    {
        throw std::runtime_error("não foi possível abrir " + path);
    }
    MarketState state = readState(in);
    state.validate();
    return state;
}
