#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>

#include "Types.hpp"

namespace market {

// Leitura robusta: lê sempre a linha inteira e repete a pergunta até obter um
// valor válido. Fim da entrada lança InputClosedError (evita loop infinito).
class ConsoleInput {
private:
    std::istream& in_;
    std::ostream& out_;

    // Imprime o prompt, lê uma linha e remove espaços das pontas.
    std::string readLine(const std::string& prompt);
    void complain(const std::string& message);

public:
    ConsoleInput(std::istream& in, std::ostream& out) : in_(in), out_(out) {}

    std::int64_t readInt(const std::string& prompt, std::int64_t min, std::int64_t max);
    // Linha vazia devolve std::nullopt.
    std::optional<std::int64_t> readOptionalInt(const std::string& prompt, std::int64_t min,
                                                std::int64_t max);
    // Aceita "30", "30,5" e "30.05" e devolve centavos.
    Money readMoney(const std::string& prompt, Money min, Money max);
    Side readSide(const std::string& prompt);
    AgentStyle readStyle(const std::string& prompt);
    bool readYesNo(const std::string& prompt);
    std::string readNonEmpty(const std::string& prompt, std::size_t maxLength);
    // Linha vazia devolve fallback.
    std::string readWithDefault(const std::string& prompt, const std::string& fallback);

    // Converte texto em inteiro inteiro-e-só (rejeita "12abc", "", "1e3").
    static std::optional<std::int64_t> parseInt(const std::string& text);
    // Converte reais em texto ("30,05") em centavos.
    static std::optional<Money> parseMoney(const std::string& text);
};

}  // namespace market
