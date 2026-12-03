/*
Implementação dos utilitários básicos.

Conversões entre enums e texto, multiplicação e soma com checagem de overflow,
formatação de valores em reais e tratamento de strings.
*/

#include "Types.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>

std::string toString(Side side)
{
    switch (side)
    {
    case Side::Buy:
        return "BUY";
    case Side::Sell:
        return "SELL";
    }
    return "?";
}

std::optional<Side> parseSide(const std::string &text)
{
    const std::string value = toUpper(trim(text));
    if (value == "BUY" || value == "COMPRA" || value == "C")
    {
        return Side::Buy;
    }
    if (value == "SELL" || value == "VENDA" || value == "V")
    {
        return Side::Sell;
    }
    return std::nullopt;
}

std::string toString(AgentStyle style)
{
    switch (style)
    {
    case AgentStyle::Conservador:
        return "conservador";
    case AgentStyle::Moderado:
        return "moderado";
    case AgentStyle::Agressivo:
        return "agressivo";
    }
    return "moderado";
}

std::optional<AgentStyle> parseStyle(const std::string &text)
{
    const std::string style = toLower(trim(text));
    if (style == "conservador" || style == "1")
    {
        return AgentStyle::Conservador;
    }
    if (style == "moderado" || style == "2")
    {
        return AgentStyle::Moderado;
    }
    if (style == "agressivo" || style == "3")
    {
        return AgentStyle::Agressivo;
    }
    return std::nullopt;
}

std::string toString(OrderStatus status)
{
    switch (status)
    {
    case OrderStatus::Open:
        return "ABERTA";
    case OrderStatus::PartiallyFilled:
        return "PARCIALMENTE EXECUTADA";
    case OrderStatus::Filled:
        return "EXECUTADA";
    case OrderStatus::SelfTradeCancelled:
        return "SALDO CANCELADO (AUTONEGOCIACAO)";
    }
    return "?";
}

Money checkedMul(Money price, Quantity qty)
{
    if (price < 0 || qty < 0)
    {
        throw std::invalid_argument("multiplicação com valor negativo");
    }
    if (qty != 0 && price > std::numeric_limits<Money>::max() / qty)
    {
        throw std::overflow_error("valor monetário estoura o limite de 64 bits");
    }
    return price * qty;
}

Money checkedAdd(Money a, Money b)
{
    if ((b > 0 && a > std::numeric_limits<Money>::max() - b) ||
        (b < 0 && a < std::numeric_limits<Money>::min() - b))
    {
        throw std::overflow_error("valor monetário estoura o limite de 64 bits");
    }
    return a + b;
}

std::string formatMoney(Money minor)
{
    const bool negative = minor < 0;
    // O mínimo de int64_t não tem oposto positivo: -(minor + 1) + 1 evita o estouro.
    const auto absolute = negative ? static_cast<std::uint64_t>(-(minor + 1)) + 1
                                   : static_cast<std::uint64_t>(minor);
    const std::string reais = std::to_string(absolute / 100);

    std::string grouped;
    for (std::size_t i = 0; i < reais.size(); ++i)
    {
        if (i > 0 && (reais.size() - i) % 3 == 0)
        { // ponto a cada 3 dígitos restantes
            grouped += '.';
        }
        grouped += reais[i];
    }

    std::ostringstream out;
    out << (negative ? "-R$ " : "R$ ") << grouped << ',' << std::setw(2) << std::setfill('0')
        << absolute % 100;
    return out.str();
}

std::string toUpper(const std::string &text)
{
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c)
                   { return static_cast<char>(std::toupper(c)); });
    return result;
}

std::string toLower(const std::string &text)
{
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c)
                   { return static_cast<char>(std::tolower(c)); });
    return result;
}

std::string trim(const std::string &text)
{
    const auto isSpace = [](unsigned char c)
    { return std::isspace(c) != 0; };
    const auto first = std::find_if_not(text.begin(), text.end(), isSpace);
    const auto last = std::find_if_not(text.rbegin(), text.rend(), isSpace).base();
    return first < last ? std::string(first, last) : std::string();
}
