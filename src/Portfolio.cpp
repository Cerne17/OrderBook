#include "Portfolio.hpp"

#include <utility>

#include "Errors.hpp"

namespace market {

Portfolio::Portfolio(Id id, std::string name, Holdings holdings, Money initialEquity,
                     std::optional<AgentProfile> profile)
    : id_(id),
      name_(std::move(name)),
      holdings_(holdings),
      initialEquity_(initialEquity),
      profile_(std::move(profile)) {
    if (id_ <= 0) {
        throw ValidationError("ID de participante deve ser positivo");
    }
    if (name_.empty()) {
        throw ValidationError("nome do participante não pode ser vazio");
    }
    if (holdings_.cashFree < 0 || holdings_.cashReserved < 0 || holdings_.sharesFree < 0 ||
        holdings_.sharesReserved < 0 || initialEquity_ < 0) {
        throw ValidationError("saldos do participante " + std::to_string(id_) +
                              " não podem ser negativos");
    }
    // Garante que os totais cabem em int64_t.
    checkedAdd(holdings_.cashFree, holdings_.cashReserved);
    checkedAdd(holdings_.sharesFree, holdings_.sharesReserved);
    if (profile_) {
        profile_->validate();
    }
}

void Portfolio::requirePositive(std::int64_t value, const std::string& what) {
    if (value <= 0) {
        throw ValidationError(what + " deve ser positivo: " + std::to_string(value));
    }
}

const AgentProfile& Portfolio::profile() const {
    if (!profile_) {
        throw ValidationError("participante " + std::to_string(id_) + " é manual e não tem perfil");
    }
    return *profile_;
}

Money Portfolio::equityAt(Money priceMinor) const {
    return checkedAdd(cashTotal(), checkedMul(priceMinor, sharesTotal()));
}

void Portfolio::reserveCash(Money amount) {
    requirePositive(amount, "valor a reservar");
    if (amount > holdings_.cashFree) {
        throw InsufficientResourcesError("caixa livre insuficiente: precisa " + formatMoney(amount) +
                                         ", tem " + formatMoney(holdings_.cashFree));
    }
    holdings_.cashFree -= amount;
    holdings_.cashReserved += amount;
}

void Portfolio::releaseCash(Money amount) {
    requirePositive(amount, "valor a liberar");
    if (amount > holdings_.cashReserved) {
        throw ValidationError("liberação de caixa maior que o reservado");
    }
    holdings_.cashReserved -= amount;
    holdings_.cashFree += amount;
}

void Portfolio::reserveShares(Quantity qty) {
    requirePositive(qty, "quantidade a reservar");
    if (qty > holdings_.sharesFree) {
        throw InsufficientResourcesError("ações livres insuficientes: precisa " +
                                         std::to_string(qty) + ", tem " +
                                         std::to_string(holdings_.sharesFree));
    }
    holdings_.sharesFree -= qty;
    holdings_.sharesReserved += qty;
}

void Portfolio::releaseShares(Quantity qty) {
    requirePositive(qty, "quantidade a liberar");
    if (qty > holdings_.sharesReserved) {
        throw ValidationError("liberação de ações maior que o reservado");
    }
    holdings_.sharesReserved -= qty;
    holdings_.sharesFree += qty;
}

void Portfolio::settleBuy(Quantity qty, Money tradePrice, Money limitPrice) {
    requirePositive(qty, "quantidade do negócio");
    requirePositive(tradePrice, "preço do negócio");
    if (tradePrice > limitPrice) {
        throw ValidationError("preço do negócio acima do limite da compra");
    }
    const Money reserved = checkedMul(limitPrice, qty);
    if (reserved > holdings_.cashReserved) {
        throw ValidationError("liquidação de compra maior que o caixa reservado");
    }
    const Money refund = checkedMul(limitPrice - tradePrice, qty);
    const Money newCashFree = checkedAdd(holdings_.cashFree, refund);
    const Quantity newSharesFree = checkedAdd(holdings_.sharesFree, qty);
    checkedAdd(newSharesFree, holdings_.sharesReserved);
    holdings_.cashReserved -= reserved;
    holdings_.cashFree = newCashFree;  // devolução da diferença
    holdings_.sharesFree = newSharesFree;
}

void Portfolio::settleSell(Quantity qty, Money tradePrice) {
    requirePositive(qty, "quantidade do negócio");
    requirePositive(tradePrice, "preço do negócio");
    if (qty > holdings_.sharesReserved) {
        throw ValidationError("liquidação de venda maior que as ações reservadas");
    }
    const Money proceeds = checkedMul(tradePrice, qty);
    const Money newCash = checkedAdd(holdings_.cashFree, proceeds);
    checkedAdd(newCash, holdings_.cashReserved);
    holdings_.sharesReserved -= qty;
    holdings_.cashFree = newCash;
}

}  // namespace market
