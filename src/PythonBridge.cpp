#include "PythonBridge.hpp"

#include <limits>
#include <utility>

#include "Errors.hpp"

namespace py = pybind11;

namespace market {

namespace {
constexpr std::int64_t kInt64Min = std::numeric_limits<std::int64_t>::min();
constexpr std::int64_t kInt64Max = std::numeric_limits<std::int64_t>::max();

// Só a primeira linha da mensagem de erro do Python ("Tipo: mensagem"), sem traceback.
std::string firstLine(const char* text) {
    const std::string full = text == nullptr ? "" : text;
    return full.substr(0, full.find('\n'));
}

// Converte um objeto Python em std::string; qualquer falha de conversão vira BridgeError.
std::string toStdString(const py::handle& value, const std::string& where) {
    try {
        return value.cast<std::string>();
    } catch (const py::cast_error&) {
        throw BridgeError(where + ": texto não pôde ser convertido");
    } catch (const py::error_already_set& error) {
        throw BridgeError(where + ": texto não pôde ser convertido: " + firstLine(error.what()));
    }
}

std::string typeName(const py::handle& value) {
    return toStdString(py::str(py::type::of(value).attr("__name__")), "tipo");
}
}  // namespace

PythonBridge::PythonBridge(const std::string& moduleDir, const std::string& moduleName) {
    try {
        // insert(0, ...) garante que o nosso arquivo tem prioridade sobre
        // qualquer pacote instalado com o mesmo nome.
        py::module_::import("sys").attr("path").attr("insert")(0, moduleDir);
        module_ = py::module_::import(moduleName.c_str());
    } catch (const py::error_already_set& error) {
        throw BridgeError("não foi possível importar '" + moduleName + "' de '" + moduleDir +
                          "': " + firstLine(error.what()));
    }
}

template <typename... Args>
py::object PythonBridge::invoke(const std::string& function, Args&&... args) {
    try {
        return module_.attr(function.c_str())(std::forward<Args>(args)...);
    } catch (const py::error_already_set& error) {
        throw BridgeError("erro em " + function + ": " + firstLine(error.what()));
    } catch (const py::cast_error& error) {
        throw BridgeError("conversão para " + function + " falhou: " + firstLine(error.what()));
    }
}

// -----------------------------------------------------------------------------
// C++ -> Python
// -----------------------------------------------------------------------------
py::object PythonBridge::toPy(const std::optional<std::int64_t>& value) {
    if (!value) {
        return py::none();
    }
    return py::int_(*value);
}

py::dict PythonBridge::toPy(const ProfileOverrides& overrides) {
    py::dict result;
    if (overrides.buyBiasBps) {
        result["buy_bias_bps"] = *overrides.buyBiasBps;
    }
    if (overrides.maxLot) {
        result["max_lot"] = *overrides.maxLot;
    }
    if (overrides.intervalRounds) {
        result["interval_rounds"] = *overrides.intervalRounds;
    }
    if (overrides.priceMarginBps) {
        result["price_margin_bps"] = *overrides.priceMarginBps;
    }
    return result;
}

py::dict PythonBridge::toPy(const AgentProfile& profile) {
    py::dict result;
    result["buy_bias_bps"] = profile.buyBiasBps;
    result["max_lot"] = profile.maxLot;
    result["interval_rounds"] = profile.intervalRounds;
    result["price_margin_bps"] = profile.priceMarginBps;
    return result;
}

py::dict PythonBridge::toPy(const RoundContext& context) {
    py::dict result;
    result["round"] = context.round;
    result["ticker"] = context.ticker;
    result["reference_price_minor"] = context.referencePriceMinor;
    result["last_price_minor"] = toPy(context.lastPriceMinor);
    result["tick_size_minor"] = context.tickSizeMinor;
    result["best_bid_minor"] = toPy(context.bestBidMinor);
    result["best_ask_minor"] = toPy(context.bestAskMinor);
    return result;
}

py::dict PythonBridge::toPy(const AgentSnapshot& agent) {
    py::dict result;
    result["agent_id"] = agent.agentId;
    result["profile"] = toPy(agent.profile);
    result["cash_free_minor"] = agent.cashFreeMinor;
    result["shares_free"] = agent.sharesFree;
    return result;
}

py::dict PythonBridge::toPy(const Trade& trade) {
    py::dict result;
    result["trade_id"] = trade.id;
    result["round"] = trade.round;
    result["buyer_id"] = trade.buyerId;
    result["seller_id"] = trade.sellerId;
    result["qty"] = trade.qty;
    result["price_minor"] = trade.priceMinor;
    return result;
}

py::dict PythonBridge::toPy(const PortfolioSnapshot& portfolio) {
    py::dict result;
    result["participant_id"] = portfolio.participantId;
    result["cash_total_minor"] = portfolio.cashTotalMinor;
    result["shares_total"] = portfolio.sharesTotal;
    result["initial_equity_minor"] = portfolio.initialEquityMinor;
    return result;
}

// -----------------------------------------------------------------------------
// Python -> C++: validação de forma
// -----------------------------------------------------------------------------
py::dict PythonBridge::requireDict(const py::handle& value, const std::string& where) {
    if (!py::isinstance<py::dict>(value)) {
        throw BridgeError(where + ": esperado dict, recebido " +
                          typeName(value));
    }
    return py::reinterpret_borrow<py::dict>(value);
}

py::list PythonBridge::requireList(const py::handle& value, const std::string& where) {
    if (!py::isinstance<py::list>(value)) {
        throw BridgeError(where + ": esperado list, recebido " +
                          typeName(value));
    }
    return py::reinterpret_borrow<py::list>(value);
}

std::int64_t PythonBridge::requireInt(const py::dict& source, const std::string& key,
                                      std::int64_t min, std::int64_t max,
                                      const std::string& where) {
    if (!source.contains(key)) {
        throw BridgeError(where + ": chave ausente '" + key + "'");
    }
    const py::handle value = source[key.c_str()];
    // bool é subclasse de int em Python: precisa ser testado antes.
    if (py::isinstance<py::bool_>(value) || !py::isinstance<py::int_>(value)) {
        throw BridgeError(where + "." + key + ": esperado int");
    }
    std::int64_t result = 0;
    try {
        result = value.cast<std::int64_t>();
    } catch (const py::cast_error&) {
        throw BridgeError(where + "." + key + ": inteiro não cabe em 64 bits");
    }
    if (result < min || result > max) {
        throw BridgeError(where + "." + key + " fora da faixa [" + std::to_string(min) + ", " +
                          std::to_string(max) + "]: " + std::to_string(result));
    }
    return result;
}

std::optional<std::int64_t> PythonBridge::optionalInt(const py::dict& source,
                                                      const std::string& key, std::int64_t min,
                                                      std::int64_t max, const std::string& where) {
    if (!source.contains(key)) {
        throw BridgeError(where + ": chave ausente '" + key + "'");
    }
    if (source[key.c_str()].is_none()) {
        return std::nullopt;
    }
    return requireInt(source, key, min, max, where);
}

std::string PythonBridge::requireStr(const py::dict& source, const std::string& key,
                                     const std::string& where) {
    if (!source.contains(key)) {
        throw BridgeError(where + ": chave ausente '" + key + "'");
    }
    const py::handle value = source[key.c_str()];
    if (!py::isinstance<py::str>(value)) {
        throw BridgeError(where + "." + key + ": esperado str");
    }
    return toStdString(value, where + "." + key);
}

AgentProfile PythonBridge::parseProfile(const py::handle& result, AgentStyle style, Seed seed) {
    const std::string where = "generate_profile";
    const py::dict data = requireDict(result, where);
    AgentProfile profile;
    profile.style = style;
    profile.seed = seed;
    profile.buyBiasBps = requireInt(data, "buy_bias_bps", 0, 10000, where);
    profile.maxLot = requireInt(data, "max_lot", 1, 100, where);
    profile.intervalRounds = requireInt(data, "interval_rounds", 1, 100, where);
    profile.priceMarginBps = requireInt(data, "price_margin_bps", 0, 1000, where);
    try {
        profile.validate();
    } catch (const ValidationError& error) {
        throw BridgeError(where + ": perfil inválido: " + error.what());
    }
    return profile;
}

SuggestedOrder PythonBridge::parseSuggestion(const py::handle& item, const std::string& where) {
    const py::dict data = requireDict(item, where);
    // O contrato é estrito: só "BUY" ou "SELL" (parseSide aceitaria "compra").
    const std::string side = requireStr(data, "side", where);
    if (side != "BUY" && side != "SELL") {
        throw BridgeError(where + ".side deve ser \"BUY\" ou \"SELL\"");
    }
    SuggestedOrder order;
    order.agentId = requireInt(data, "agent_id", 1, kInt64Max, where);
    order.side = side == "BUY" ? Side::Buy : Side::Sell;
    order.qty = requireInt(data, "qty", 1, kMaxQuantity, where);
    order.priceMinor = requireInt(data, "price_minor", 1, kMaxMoney, where);
    return order;
}

Report PythonBridge::parseReport(const py::handle& result) {
    const std::string where = "compute_report";
    const py::dict data = requireDict(result, where);
    Report report;
    report.volume = requireInt(data, "volume", 0, kInt64Max, where);
    report.vwapMinor = optionalInt(data, "vwap_minor", 1, kInt64Max, where);
    if ((report.volume == 0) != !report.vwapMinor.has_value()) {
        throw BridgeError(where + ": vwap_minor deve ser None se, e só se, volume == 0");
    }
    if (!data.contains("participants")) {
        throw BridgeError(where + ": chave ausente 'participants'");
    }
    const py::list participants = requireList(data["participants"], where + ".participants");
    for (std::size_t i = 0; i < participants.size(); ++i) {
        const std::string itemWhere = where + ".participants[" + std::to_string(i) + "]";
        const py::dict item = requireDict(participants[i], itemWhere);
        ParticipantResult entry;
        entry.participantId = requireInt(item, "participant_id", 1, kInt64Max, itemWhere);
        entry.equityMinor = requireInt(item, "equity_minor", 0, kInt64Max, itemWhere);
        entry.changeMinor = requireInt(item, "change_minor", kInt64Min, kInt64Max, itemWhere);
        report.participants.push_back(entry);
    }
    return report;
}

// -----------------------------------------------------------------------------
// API pública
// -----------------------------------------------------------------------------
AgentProfile PythonBridge::generateProfile(AgentStyle style, const ProfileOverrides& overrides,
                                           Seed seed) {
    const py::object result = invoke("generate_profile", toString(style), toPy(overrides), seed);
    return parseProfile(result, style, seed);
}

SuggestionBatch PythonBridge::suggestOrders(const RoundContext& context,
                                            const std::vector<AgentSnapshot>& agents, Seed seed) {
    py::list agentList;
    for (const AgentSnapshot& agent : agents) {
        agentList.append(toPy(agent));
    }
    const py::object result = invoke("suggest_orders", toPy(context), agentList, seed);
    const py::list items = requireList(result, "suggest_orders");  // falha global

    SuggestionBatch batch;
    for (std::size_t i = 0; i < items.size(); ++i) {
        const std::string where = "sugestão[" + std::to_string(i) + "]";
        try {
            batch.orders.push_back(parseSuggestion(items[i], where));
        } catch (const BridgeError& error) {
            batch.malformed.push_back(error.what());  // falha individual
        }
    }
    return batch;
}

Report PythonBridge::computeReport(const std::vector<Trade>& trades,
                                   const std::vector<PortfolioSnapshot>& portfolios,
                                   Money lastPriceMinor) {
    py::list tradeList;
    for (const Trade& trade : trades) {
        tradeList.append(toPy(trade));
    }
    py::list portfolioList;
    for (const PortfolioSnapshot& portfolio : portfolios) {
        portfolioList.append(toPy(portfolio));
    }
    const py::object result = invoke("compute_report", tradeList, portfolioList, lastPriceMinor);
    Report report = parseReport(result);

    // Identidades: um resultado por carteira enviada, na mesma ordem.
    if (report.participants.size() != portfolios.size()) {
        throw BridgeError("compute_report: número de participantes diferente do enviado");
    }
    for (std::size_t i = 0; i < portfolios.size(); ++i) {
        if (report.participants[i].participantId != portfolios[i].participantId) {
            throw BridgeError("compute_report: participantes fora de ordem ou desconhecidos");
        }
    }
    return report;
}

}  // namespace market
