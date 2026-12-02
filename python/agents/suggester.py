"""
Sugestão de ordens pelos agentes.

A cada rodada, cada agente cujo intervalo coincide com a rodada decide se compra
ou vende, quanto e a que preço, de acordo com o seu perfil. O sorteio usa uma
semente derivada da rodada, do agente e da semente informada, então a
mesma entrada gera sempre as mesmas ordens.
"""

import random

BPS_DENOMINATOR = 10_000  # 10_000 bps = 100%


def _price(context, side, offset_bps):
    # Compra paga até `offset_bps` acima da referência; venda aceita até `offset_bps` abaixo.
    # O arredondamento ao tick é sempre em direção à referência, para não passar da margem.
    reference = context["reference_price_minor"]
    tick = context["tick_size_minor"]
    displacement = reference * offset_bps // (BPS_DENOMINATOR * tick) * tick
    return reference + displacement if side == "BUY" else reference - displacement


def _max_qty(agent, side, price):
    # Quantidade máxima: limitada pelo lote, pelo caixa (compra) ou pelas ações livres (venda).
    if side == "BUY":
        return min(agent["profile"]["max_lot"], agent["cash_free_minor"] // price)
    return min(agent["profile"]["max_lot"], agent["shares_free"])


def suggest_orders(context, agents, seed):
    """
    Sugere as ordens dos agentes em uma rodada.
    Args:
        context: dict com `round`, `ticker`, `reference_price_minor`, `last_price_minor`,
            `tick_size_minor`, `best_bid_minor` e `best_ask_minor`.
        agents: lista de dicts com `agent_id`, `profile`, `cash_free_minor` e `shares_free`.
        seed: semente da rodada; mesma entrada e mesma semente geram as mesmas ordens.
    Returns:
        list[dict]: ordens com `agent_id`, `side` ("BUY" ou "SELL"), `qty` e `price_minor`, na
            ordem de `agents`. Agentes que não atuam na rodada ou não conseguem operar não
            geram ordem; se o lado sorteado não for possível, tenta o outro.
    """
    orders = []
    for agent in agents:
        profile = agent["profile"]
        if (context["round"] + agent["agent_id"]) % profile["interval_rounds"] != 0:
            continue
        rng = random.Random(f"{seed}:{context['round']}:{agent['agent_id']}")
        preferred = "BUY" if rng.randrange(BPS_DENOMINATOR) < profile["buy_bias_bps"] else "SELL"
        other = "SELL" if preferred == "BUY" else "BUY"
        offset_bps = rng.randint(0, profile["price_margin_bps"])
        for side in (preferred, other):
            price = _price(context, side, offset_bps)
            cap = _max_qty(agent, side, price)
            if cap >= 1:
                orders.append({"agent_id": agent["agent_id"], "side": side,
                               "qty": rng.randint(1, cap), "price_minor": price})
                break
    return orders
