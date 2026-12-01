#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <pybind11/embed.h>

#include "AgentProfile.hpp"
#include "BridgeTypes.hpp"
#include "Trade.hpp"
#include "Types.hpp"

namespace market {

// Única porta de entrada para o Python. Converte structs C++ em dicts/listas,
// chama as três funções do pacote agents e valida rigorosamente o retorno.
class PythonBridge {
private:
    // A ordem importa: membros são destruídos na ordem inversa da declaração,
    // então module_ (um py::object) morre antes de o interpretador finalizar.
    pybind11::scoped_interpreter interpreter_;
    pybind11::module_ module_;

    template <typename... Args>
    pybind11::object invoke(const std::string& function, Args&&... args);

    static pybind11::object toPy(const std::optional<std::int64_t>& value);
    static pybind11::dict toPy(const ProfileOverrides& overrides);
    static pybind11::dict toPy(const AgentProfile& profile);
    static pybind11::dict toPy(const RoundContext& context);
    static pybind11::dict toPy(const AgentSnapshot& agent);
    static pybind11::dict toPy(const Trade& trade);
    static pybind11::dict toPy(const PortfolioSnapshot& portfolio);

    static AgentProfile parseProfile(const pybind11::handle& result, AgentStyle style, Seed seed);
    static SuggestedOrder parseSuggestion(const pybind11::handle& item, const std::string& where);
    static Report parseReport(const pybind11::handle& result);

    static pybind11::dict requireDict(const pybind11::handle& value, const std::string& where);
    static pybind11::list requireList(const pybind11::handle& value, const std::string& where);
    static std::int64_t requireInt(const pybind11::dict& source, const std::string& key,
                                   std::int64_t min, std::int64_t max, const std::string& where);
    static std::optional<std::int64_t> optionalInt(const pybind11::dict& source,
                                                   const std::string& key, std::int64_t min,
                                                   std::int64_t max, const std::string& where);
    static std::string requireStr(const pybind11::dict& source, const std::string& key,
                                  const std::string& where);

public:
    // Inicia o interpretador, coloca moduleDir no sys.path e importa o módulo.
    // Lança BridgeError se o import falhar.
    PythonBridge(const std::string& moduleDir, const std::string& moduleName);
    PythonBridge(const PythonBridge& other) = delete;
    PythonBridge& operator=(const PythonBridge& other) = delete;

    AgentProfile generateProfile(AgentStyle style, const ProfileOverrides& overrides, Seed seed);
    // Falha global (exceção ou retorno que não é lista) lança BridgeError;
    // itens malformados vão para SuggestionBatch::malformed.
    SuggestionBatch suggestOrders(const RoundContext& context,
                                  const std::vector<AgentSnapshot>& agents, Seed seed);
    Report computeReport(const std::vector<Trade>& trades,
                         const std::vector<PortfolioSnapshot>& portfolios, Money lastPriceMinor);
};

}  // namespace market
