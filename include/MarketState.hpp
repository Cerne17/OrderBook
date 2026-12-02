#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "OrderBook.hpp"
#include "Portfolio.hpp"
#include "Trade.hpp"
#include "Types.hpp"

// Ativo negociado, definido no início da sessão.
struct AssetConfig {
    std::string ticker;
    Money referencePriceMinor = 0;
    Money tickSizeMinor = 1;

    bool isOnTick(Money priceMinor) const {
        return priceMinor > 0 && tickSizeMinor > 0 && priceMinor % tickSizeMinor == 0;
    }
    // Ticker de 1 a 12 letras/dígitos, tick positivo, referência no tick.
    // Lança std::invalid_argument.
    void validate() const;
};

// Tudo o que vai para o TXT. Carregar = montar um MarketState temporário,
// validar e só então substituir o da sessão.
struct MarketState {
    AssetConfig asset;

    // Contadores globais da sessão. IDs começam em 1.
    std::int64_t round = 0;
    Id nextParticipantId = 1;
    Id nextOrderId = 1;
    Id nextTradeId = 1;
    Seed lastRoundsSeed = 0;

    std::optional<Money> lastPriceMinor;
    OrderBook book;
    std::vector<Portfolio> portfolios;
    std::vector<Trade> trades;

    // Último preço negociado; sem negócios, o preço de referência.
    Money markPrice() const { return lastPriceMinor.value_or(asset.referencePriceMinor); }
    bool hasPortfolio(Id id) const;
    // Lançam std::out_of_range.
    Portfolio& requirePortfolio(Id id);
    const Portfolio& requirePortfolio(Id id) const;
    // Confere as invariantes (IDs, reservas x livro, negócios, último preço).
    // Lança std::invalid_argument (ou std::overflow_error se um patrimônio estourar int64).
    void validate() const;
};
