#include "Types.hpp"
#include "Errors.hpp"

#include <limits>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include <cctype>

namespace market {

std::string toString(Side side) {
    if (side == Side::Buy)
    {
        return "BUY";
    }
    else
        return "SELL";
}

std::optional<Side> parseSide(const std::string& text) {
    const std::string value = toUpper(trim(text));
    if (value == "BUY" || value == "COMPRA" || value == "C") {
        return Side::Buy;
    }
    if (value == "SELL" || value == "VENDA" || value == "V") {
        return Side::Sell;
    }
    return std::nullopt;
}

std::string toString(AgentStyle style)
{
    if (style == AgentStyle::Conservador)
    {
        return "conservador";
    }
    else if (style == AgentStyle::Moderado)
    {
        return "moderado";
    }
    else if (style == AgentStyle::Agressivo)
    {
        return "agressivo";
    }
    return "moderado";
}

std::optional<AgentStyle> parseStyle(const std::string& text)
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

std::string toString(ParticipantType type)
{
    if (type == ParticipantType::Manual)
    {
        return "MANUAL";
    }
    else
        return "AGENT"; 
}

std::string toString(OrderStatus status)
{
    if (status == OrderStatus::Open)
    {
        return "ABERTA";
    }
    else if (status == OrderStatus::PartiallyFilled)
    {
        return "PARCIALMENTE EXECUTADA";
    }
    else if (status == OrderStatus::Filled)
    {
        return "EXECUTADA";
    }
    else if (status == OrderStatus::SelfTradeCancelled)
    {
        return "SALDO CANCELADO (AUTONEGOCIACAO)";
    }
    else if (status == OrderStatus::Rejected)
    {
        return "REJEITADA";
    }
    return "?";
}

Money checkedMul(Money price, Quantity qty) {
    if (price < 0 || qty < 0) {
        throw ValidationError("multiplicação com valor negativo");
    }
    if (qty != 0 && price > std::numeric_limits<Money>::max() / qty) {
        throw ValidationError("valor monetário estoura o limite de 64 bits");
    }
    return price * qty;
}

Money checkedAdd(Money a, Money b) {
    if ((b > 0 && a > std::numeric_limits<Money>::max() - b) ||
        (b < 0 && a < std::numeric_limits<Money>::min() - b)) {
        throw ValidationError("valor monetário estoura o limite de 64 bits");
    }
    return a + b;
}


std::string formatMoney(Money minor) {
    // Salva se o numero é negativo ou não
    const bool negative = minor < 0;
    // Como limite de negativo e positivo diferem por 1 , apenas transformar em unsigned poderia explodir o limite
    const auto absolute = negative ? static_cast<std::uint64_t>(-(minor + 1)) + 1 // operação para transformar para unsigned sem estourar o limite
                                   : static_cast<std::uint64_t>(minor); // Se positivo, só transforma
    const std::string reais = std::to_string(absolute / 100); // remove os centavos

    std::string grouped;
    for (std::size_t i = 0; i < reais.size(); ++i) {
        if (i > 0 && (reais.size() - i) % 3 == 0) { // Se numero de digitos que faltam é mult de 3, coloca ponto
            grouped += '.';
        }
        grouped += reais[i];
    }

    std::ostringstream out;
    out << (negative ? "-R$ " : "R$ ") << grouped << ','
        << std::setw(2) << std::setfill('0') << absolute % 100;
    return out.str();
}

std::string toUpper(const std::string& text) {
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    return result;
}

std::string toLower(const std::string& text) {
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

std::string trim(const std::string& text) {
    const auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
    const auto first = std::find_if_not(text.begin(), text.end(), isSpace);
    const auto last = std::find_if_not(text.rbegin(), text.rend(), isSpace).base();
    return first < last ? std::string(first, last) : std::string();
}

}