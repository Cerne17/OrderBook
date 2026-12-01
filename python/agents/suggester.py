"""
Sugestão de ordens pelos agentes.

A cada rodada, cada agente cujo intervalo coincide com a rodada decide se compra
ou vende, quanto e a que preço, de acordo com o seu perfil. O sorteio usa uma
semente derivada da rodada, do agente e da semente informada (se houver), então a mesma entrada gera sempre as
mesmas ordens.

Constantes:
- BPS_DENOMINATOR: 10_000 bps = 100%.

Classes:
- OrderSuggester: decide a ordem de um agente a partir do perfil e do mercado.
"""

import random
from typing import Optional

from .market import AgentView, MarketContext, Suggestion
from .validation import INT64_MAX, Side

BPS_DENOMINATOR = 10_000


class OrderSuggester:
    """Decide as ordens dos agentes em uma rodada."""

    @classmethod
    def suggest_all(cls, context: MarketContext, views: list[AgentView],
                    seed: Optional[int] = None) -> list[Suggestion]:
        """
        Sugere ordens para todos os agentes que atuam na rodada.
        Args:
            context: estado do mercado no início da rodada.
            views: visão de cada agente (perfil, caixa e ações livres).
            seed: semente da rodada; com None, o sorteio depende só de rodada e agente.
        Returns:
            list[Suggestion]: uma ordem por agente que atua e pode operar, na ordem de `views`.
        Raises:
            ValueError: se o preço sugerido ultrapassar a faixa de int64.
        """
        suggestions = []
        for view in views:
            suggestion = cls.suggest_one(context, view, seed)
            if suggestion is not None:
                suggestions.append(suggestion)
        return suggestions

    @classmethod
    def suggest_one(cls, context: MarketContext, view: AgentView,
                    seed: Optional[int] = None) -> Optional[Suggestion]:
        """
        Sugere a ordem de um agente.
        Args:
            context: estado do mercado no início da rodada.
            view: visão do agente.
            seed: semente da rodada; mesma semente, mesmas ordens.
        Returns:
            Suggestion | None: None se o agente não atua nesta rodada ou não tem saldo
                nem ações para operar em nenhum dos lados.
        """
        if not view.acts_on(context.round):
            return None
        key = f"{context.round}:{view.agent_id}" if seed is None else f"{seed}:{context.round}:{view.agent_id}"
        rng = random.Random(key)
        preferred = Side.BUY if rng.randrange(BPS_DENOMINATOR) < view.profile.buy_bias_bps else Side.SELL
        other = Side.SELL if preferred == Side.BUY else Side.BUY
        offset_bps = rng.randint(0, view.profile.price_margin_bps)
        for side in (preferred, other):
            price = cls._price(context, side, offset_bps)
            qty_cap = view.max_qty(side, price)
            if qty_cap >= 1:
                return Suggestion(view.agent_id, side, rng.randint(1, qty_cap), price)
        return None

    @staticmethod
    def _price(context: MarketContext, side: Side, offset_bps: int) -> int:
        # Compra paga até `offset_bps` acima da âncora; venda aceita até `offset_bps` abaixo.
        # O resultado é arredondado ao tick mais próximo e nunca fica abaixo de um tick.
        sign = 1 if side == Side.BUY else -1
        raw = context.anchor_minor * (BPS_DENOMINATOR + sign * offset_bps) // BPS_DENOMINATOR
        tick = context.tick_size_minor
        price = max(tick, (raw + tick // 2) // tick * tick)
        if price > INT64_MAX:
            raise ValueError(f"preço sugerido fora da faixa de int64: {price}")
        return price
