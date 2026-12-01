"""
Relatório final da simulação.

O C++ envia os negócios executados e a carteira final de cada participante; o
relatório avalia cada carteira a mercado, pelo preço do último negócio, e
calcula o lucro ou prejuízo (PnL) em relação ao patrimônio inicial.

Classes:
- TradeRecord: negócio executado.
- PortfolioView: carteira de um participante.
- ParticipantResult: resultado de um participante.
- Report: relatório consolidado.
- ReportCalculator: calcula o relatório a partir dos negócios e das carteiras.
"""

from dataclasses import dataclass

from .validation import INT64_MAX, INT64_MIN, FieldReader, require_list, require_unique


@dataclass(frozen=True)
class TradeRecord:
    """Negócio executado no livro."""

    qty: int
    price_minor: int
    trade_id: int

    @classmethod
    def from_dict(cls, data, where="trade") -> "TradeRecord":
        """
        Cria um negócio a partir de um dict.
        Raises:
            TypeError: se `data` não for dict ou algum campo não for int.
            ValueError: se faltar chave ou algum valor for menor que 1.
        """
        reader = FieldReader(data, where)
        return cls(
            qty=reader.positive("qty"),
            price_minor=reader.positive("price_minor"),
            trade_id=reader.positive("trade_id"),
        )

    @classmethod
    def parse_list(cls, items: list) -> list["TradeRecord"]:
        """
        Valida uma lista de dicts de negócios.
        Raises:
            TypeError: se `items` não for list.
            ValueError: se algum negócio for inválido ou houver `trade_id` repetido.
        """
        require_list(items, "trades")
        trades = [cls.from_dict(item, f"trades[{index}]") for index, item in enumerate(items)]
        require_unique([trade.trade_id for trade in trades], "trade_id")
        return trades

    @property
    def notional(self) -> int:
        # Valor financeiro do negócio, em unidades menores da moeda.
        return self.qty * self.price_minor


@dataclass(frozen=True)
class PortfolioView:
    """Carteira final de um participante, somando o que está livre e o que está bloqueado."""

    participant_id: int
    cash_total_minor: int
    shares_total: int
    initial_equity_minor: int

    @classmethod
    def from_dict(cls, data, where="portfolio") -> "PortfolioView":
        """
        Cria uma carteira a partir de um dict.
        Raises:
            TypeError: se `data` não for dict ou algum campo não for int.
            ValueError: se faltar chave ou algum valor for negativo.
        """
        reader = FieldReader(data, where)
        return cls(
            participant_id=reader.integer("participant_id"),
            cash_total_minor=reader.non_negative("cash_total_minor"),
            shares_total=reader.non_negative("shares_total"),
            initial_equity_minor=reader.non_negative("initial_equity_minor"),
        )

    @classmethod
    def parse_list(cls, items: list) -> list["PortfolioView"]:
        """
        Valida uma lista de dicts de carteiras.
        Raises:
            TypeError: se `items` não for list.
            ValueError: se alguma carteira for inválida ou houver `participant_id` repetido.
        """
        require_list(items, "portfolios")
        views = [cls.from_dict(item, f"portfolios[{index}]") for index, item in enumerate(items)]
        require_unique([view.participant_id for view in views], "participant_id")
        return views

    def equity_at(self, price_minor: int) -> int:
        """Patrimônio avaliado ao preço dado: caixa mais ações valorizadas a `price_minor`."""
        return self.cash_total_minor + self.shares_total * price_minor


@dataclass(frozen=True)
class ParticipantResult:
    """Resultado final de um participante."""

    participant_id: int
    equity_minor: int
    pnl_minor: int

    def to_dict(self) -> dict:
        return {
            "participant_id": self.participant_id,
            "equity_minor": self.equity_minor,
            "pnl_minor": self.pnl_minor,
        }


@dataclass(frozen=True)
class Report:
    """Relatório consolidado da simulação."""

    total_qty: int
    last_price_minor: int
    results: tuple[ParticipantResult, ...]

    def to_dict(self) -> dict:
        return {
            "total_qty": self.total_qty,
            "last_price_minor": self.last_price_minor,
            "results": [result.to_dict() for result in self.results],
        }


def _check_int64(value: int, name: str) -> int:
    # Resultados voltam ao C++: estouro deve falhar de forma explícita, não truncar.
    if not INT64_MIN <= value <= INT64_MAX:
        raise ValueError(f"'{name}' fora da faixa de int64: {value}")
    return value


class ReportCalculator:
    """Monta o relatório final a partir dos negócios e das carteiras."""

    @staticmethod
    def build(trades: list[TradeRecord], portfolios: list[PortfolioView]) -> Report:
        """
        Calcula o relatório.
        Args:
            trades: negócios executados; o de maior `trade_id` define o preço de avaliação.
            portfolios: carteira final de cada participante.
        Returns:
            Report: quantidade total negociada, preço de avaliação e resultado por participante,
                na mesma ordem de `portfolios`.
        Raises:
            ValueError: se não houver negócios (não há preço para avaliar as carteiras) ou se
                total_qty, equity_minor ou pnl_minor saírem da faixa de int64.
        """
        if not trades:
            raise ValueError("sem negócios: não há preço de mercado para avaliar as carteiras")
        last_price = max(trades, key=lambda trade: trade.trade_id).price_minor
        results = []
        for view in portfolios:
            equity = _check_int64(view.equity_at(last_price), f"equity_minor[{view.participant_id}]")
            pnl = _check_int64(equity - view.initial_equity_minor, f"pnl_minor[{view.participant_id}]")
            results.append(ParticipantResult(view.participant_id, equity, pnl))
        return Report(
            total_qty=_check_int64(sum(trade.qty for trade in trades), "total_qty"),
            last_price_minor=last_price,
            results=tuple(results),
        )
