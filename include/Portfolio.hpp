/*
Carteira de um participante, manual ou agente.

Separa o saldo livre do reservado em ordens abertas, tanto em caixa quanto em ações, e
oferece as operações de reserva, liberação e liquidação.
*/

#pragma once

#include <optional>
#include <string>

#include "AgentProfile.hpp"
#include "Types.hpp"

// Saldos de um participante. "Reservado" é o que está preso em ordens abertas.
struct Holdings
{
    Money cashFree = 0;
    Money cashReserved = 0;
    Quantity sharesFree = 0;
    Quantity sharesReserved = 0;
};

// Carteira e dados cadastrais de um participante (manual ou agente).
// Agente tem perfil; participante manual não.
class Portfolio
{
private:
    Id id_;
    std::string name_;
    Holdings holdings_;
    Money initialEquity_;
    std::optional<AgentProfile> profile_;

    static void requirePositive(std::int64_t value, const std::string &what);

public:
    // Cadastro novo: reservas zeradas. Carga do TXT: reservas vindas do arquivo.
    Portfolio(Id id, std::string name, Holdings holdings, Money initialEquity,
              std::optional<AgentProfile> profile);

    Id id() const { return id_; }
    const std::string &name() const { return name_; }
    bool isAgent() const { return profile_.has_value(); }
    const AgentProfile &profile() const;
    const Holdings &holdings() const { return holdings_; }
    Money cashTotal() const { return holdings_.cashFree + holdings_.cashReserved; }
    Quantity sharesTotal() const { return holdings_.sharesFree + holdings_.sharesReserved; }
    Money initialEquity() const { return initialEquity_; }
    Money equityAt(Money priceMinor) const;

    // Compra: reserva caixa (qty x limite). Lança std::overflow_error se faltar saldo.
    void reserveCash(Money amount);
    void releaseCash(Money amount);
    // Venda: reserva ações. Lança std::overflow_error se faltar saldo.
    void reserveShares(Quantity qty);
    void releaseShares(Quantity qty);

    // Consome qty x limite do caixa reservado, credita as ações e devolve ao
    // caixa livre a diferença qty x (limite - preço do negócio).
    void settleBuy(Quantity qty, Money tradePrice, Money limitPrice);
    // Consome as ações reservadas e credita qty x preço no caixa livre.
    void settleSell(Quantity qty, Money tradePrice);
};
