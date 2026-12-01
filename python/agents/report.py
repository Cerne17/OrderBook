"""
Relatório final da simulação.

O C++ envia os negócios executados e a carteira final de cada participante; o
relatório avalia cada carteira a mercado, pelo último preço, e calcula a variação
do patrimônio em relação ao patrimônio inicial, além do volume e do VWAP.

Classes:
- TradeRecord: negócio executado.
- PortfolioView: carteira de um participante.
- ParticipantResult: resultado de um participante.
- Report: relatório consolidado.
- ReportCalculator: calcula o relatório a partir dos negócios e das carteiras.
"""

from dataclasses import dataclass
from typing import Optional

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
    change_minor: int

    def to_dict(self) -> dict:
        return {
            "participant_id": self.participant_id,
            "equity_minor": self.equity_minor,
            "change_minor": self.change_minor,
        }


@dataclass(frozen=True)
class Report:
    """Relatório consolidado da simulação."""

    volume: int
    vwap_minor: Optional[int]
    participants: tuple[ParticipantResult, ...]

    def to_dict(self) -> dict:
        return {
            "volume": self.volume,
            "vwap_minor": self.vwap_minor,
            "participants": [participant.to_dict() for participant in self.participants],
        }


def _check_int64(value: int, name: str) -> int:
    # Resultados voltam ao C++: estouro deve falhar de forma explícita, não truncar.
    if not INT64_MIN <= value <= INT64_MAX:
        raise ValueError(f"'{name}' fora da faixa de int64: {value}")
    return value


class ReportCalculator:
    """Monta o relatório final a partir dos negócios e das carteiras."""

    @staticmethod
    def build(trades: list[TradeRecord], portfolios: list[PortfolioView],
              last_price_minor: Optional[int] = None) -> Report:
        """
        Calcula o relatório.
        Args:
            trades: negócios executados (pode ser vazio).
            portfolios: carteira final de cada participante.
            last_price_minor: preço de avaliação das carteiras. Se None, usa o preço do negócio
                de maior `trade_id`; sem negócios, usa 0.
        Returns:
            Report: volume negociado, VWAP (preço médio ponderado por quantidade, arredondado
                para baixo; None sem negócios) e resultado por participante, na mesma ordem
                de `portfolios`.
        Raises:
            ValueError: se volume, equity_minor ou change_minor saírem da faixa de int64.
        """
        volume = _check_int64(sum(trade.qty for trade in trades), "volume")
        vwap = sum(trade.notional for trade in trades) // volume if trades else None
        if last_price_minor is not None:
            mark_price = last_price_minor
        elif trades:
            mark_price = max(trades, key=lambda trade: trade.trade_id).price_minor
        else:
            mark_price = 0
        participants = []
        for view in portfolios:
            equity = _check_int64(view.equity_at(mark_price), f"equity_minor[{view.participant_id}]")
            change = _check_int64(equity - view.initial_equity_minor, f"change_minor[{view.participant_id}]")
            participants.append(ParticipantResult(view.participant_id, equity, change))
        return Report(volume=volume, vwap_minor=vwap, participants=tuple(participants))
