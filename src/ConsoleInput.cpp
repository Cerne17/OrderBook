/*
Implementação da leitura de dados pelo terminal.

Cada função lê uma linha inteira, tenta convertê-la e repete a pergunta enquanto o valor
for inválido. Inclui a conversão de reais em texto para centavos.
*/

#include "ConsoleInput.hpp"

#include <cctype>
#include <iostream>
#include <sstream>

#include "Errors.hpp"

namespace
{

    // Imprime o prompt, lê uma linha e remove espaços das pontas.
    std::string readLine(const std::string &prompt)
    {
        std::cout << prompt << std::flush;
        std::string line;
        if (!std::getline(std::cin, line))
        {
            std::cout << '\n';
            throw InputClosedError("entrada encerrada");
        }
        return trim(line);
    }

    void complain(const std::string &message)
    {
        std::cout << "  ! " << message << '\n';
    }

} // namespace

std::optional<std::int64_t> parseInt(const std::string &text)
{
    std::istringstream stream(text);
    std::int64_t value = 0;
    char extra = 0;
    // stream >> value falha em texto não numérico e em estouro de 64 bits;
    // stream >> extra pega sobras como em "12abc".
    if (!(stream >> value) || (stream >> extra))
    {
        return std::nullopt;
    }
    return value;
}

std::optional<Money> parseMoney(const std::string &text)
{
    const std::size_t separator = text.find_first_of(".,");
    const std::string whole = text.substr(0, separator);
    const std::string fraction = separator == std::string::npos ? "" : text.substr(separator + 1);
    const auto allDigits = [](const std::string &part)
    {
        for (unsigned char c : part)
        {
            if (std::isdigit(c) == 0)
            {
                return false;
            }
        }
        return true;
    };
    // Até 13 dígitos inteiros: 13 dígitos * 100 + centavos cabe em int64_t.
    if (whole.empty() || whole.size() > 13 || !allDigits(whole) || fraction.size() > 2 ||
        !allDigits(fraction) || (separator != std::string::npos && fraction.empty()))
    {
        return std::nullopt;
    }
    Money cents = 0;
    if (!fraction.empty())
    {
        cents = std::stoll(fraction);
        if (fraction.size() == 1)
        {
            cents *= 10; // "30,5" = 30,50
        }
    }
    return std::stoll(whole) * 100 + cents;
}

std::int64_t readInt(const std::string &prompt, std::int64_t min, std::int64_t max)
{
    while (true)
    {
        const std::optional<std::int64_t> value = parseInt(readLine(prompt));
        if (value && *value >= min && *value <= max)
        {
            return *value;
        }
        complain("digite um inteiro entre " + std::to_string(min) + " e " + std::to_string(max));
    }
}

std::optional<std::int64_t> readOptionalInt(const std::string &prompt, std::int64_t min,
                                            std::int64_t max)
{
    while (true)
    {
        const std::string line = readLine(prompt);
        if (line.empty())
        {
            return std::nullopt;
        }
        const std::optional<std::int64_t> value = parseInt(line);
        if (value && *value >= min && *value <= max)
        {
            return value;
        }
        complain("digite um inteiro entre " + std::to_string(min) + " e " + std::to_string(max) +
                 ", ou deixe vazio");
    }
}

Money readMoney(const std::string &prompt, Money min, Money max)
{
    while (true)
    {
        const std::optional<Money> value = parseMoney(readLine(prompt));
        if (value && *value >= min && *value <= max)
        {
            return *value;
        }
        complain("digite um valor em reais entre " + formatMoney(min) + " e " + formatMoney(max) +
                 " (ex.: 30,05)");
    }
}

Side readSide(const std::string &prompt)
{
    while (true)
    {
        const std::optional<Side> side = parseSide(readLine(prompt));
        if (side)
        {
            return *side;
        }
        complain("digite BUY (C) ou SELL (V)");
    }
}

AgentStyle readStyle(const std::string &prompt)
{
    while (true)
    {
        const std::optional<AgentStyle> style = parseStyle(readLine(prompt));
        if (style)
        {
            return *style;
        }
        complain("digite conservador (1), moderado (2) ou agressivo (3)");
    }
}

std::string readNonEmpty(const std::string &prompt, std::size_t maxLength)
{
    while (true)
    {
        const std::string line = readLine(prompt);
        if (!line.empty() && line.size() <= maxLength)
        {
            return line;
        }
        complain("digite um texto de 1 a " + std::to_string(maxLength) + " caracteres");
    }
}

std::string readWithDefault(const std::string &prompt, const std::string &fallback)
{
    const std::string line = readLine(prompt);
    return line.empty() ? fallback : line;
}
