"""
Sugestão de ordens pelos agentes.

A cada rodada, cada agente cujo intervalo coincide com a rodada decide se compra
ou vende, quanto e a que preço, de acordo com o seu perfil. O sorteio usa uma
semente derivada da rodada, do agente e da semente informada (se houver), então a
mesma entrada gera sempre as mesmas ordens.
"""

import random

from .styles import read_profile
from .validation import (INT64_MAX, check_int, read_dict, read_int, read_items, read_key,
                         read_str)

BPS_DENOMINATOR = 10_000  # 10_000 bps = 100%


def _read_context(data):
    """Valida o contexto da rodada e o devolve como dict."""
    read_dict(data, "context")
    context = {
        "round": read_int(data, "round", "context", minimum=1),
        "ticker": read_str(data, "ticker", "context"),
        "reference_price_minor": read_int(data, "reference_price_minor", "context", minimum=1),
        "last_price_minor": read_int(data, "last_price_minor", "context", minimum=1, optional=True),
        "tick_size_minor": read_int(data, "tick_size_minor", "context", minimum=1),
        "best_bid_minor": read_int(data, "best_bid_minor", "context", minimum=1, optional=True),
        "best_ask_minor": read_int(data, "best_ask_minor", "context", minimum=1, optional=True),
    }
    bid, ask = context["best_bid_minor"], context["best_ask_minor"]
    if bid is not None and ask is not None and bid > ask:
        raise ValueError(f"livro cruzado em context: best_bid_minor ({bid}) > best_ask_minor ({ask})")
    return context


def _read_agents(items):
    """Valida a lista de agentes e a devolve como lista de dicts com perfil já validado."""
    read_items(items, "agents", "agent_id")
    agents = []
    for index, item in enumerate(items):
        where = f"agents[{index}]"
        agents.append({
            "agent_id": item["agent_id"],
            "profile": read_profile(read_key(item, "profile", where), f"{where}.profile"),
            "cash_free_minor": read_int(item, "cash_free_minor", where, minimum=0),
            "shares_free": read_int(item, "shares_free", where, minimum=0),
        })
    return agents


def _price(context, side, offset_bps):
    # Compra paga até `offset_bps` acima da âncora (último negócio ou, sem negócios, a
    # referência); venda aceita até `offset_bps` abaixo. O resultado é arredondado ao tick
    # mais próximo e nunca fica abaixo de um tick.
    anchor = context["last_price_minor"] or context["reference_price_minor"]
    sign = 1 if side == "BUY" else -1
    raw = anchor * (BPS_DENOMINATOR + sign * offset_bps) // BPS_DENOMINATOR
    tick = context["tick_size_minor"]
    price = max(tick, (raw + tick // 2) // tick * tick)
    if price > INT64_MAX:
        raise ValueError(f"preço sugerido fora da faixa de int64: {price}")
    return price


def _max_qty(agent, side, price):
    # Quantidade máxima: limitada pelo lote, pelo caixa (compra) ou pelas ações livres (venda).
    if side == "BUY":
        return min(agent["profile"]["max_lot"], agent["cash_free_minor"] // price)
    return min(agent["profile"]["max_lot"], agent["shares_free"])


def suggest_orders(context, agents, seed=None):
    """
    Sugere as ordens dos agentes em uma rodada.
    Args:
        context: dict com `round`, `ticker`, `reference_price_minor`, `last_price_minor`,
            `tick_size_minor`, `best_bid_minor` e `best_ask_minor`.
        agents: lista de dicts com `agent_id`, `profile`, `cash_free_minor` e `shares_free`.
        seed: semente da rodada (opcional); mesma entrada e mesma semente geram as mesmas ordens.
    Returns:
        list[dict]: ordens com `agent_id`, `side` ("BUY" ou "SELL"), `qty` e `price_minor`, na
            ordem de `agents`. Agentes que não atuam na rodada ou não conseguem operar não
            geram ordem; se o lado sorteado não for possível, tenta o outro.
    Raises:
        TypeError: se algum campo tiver tipo errado (inclui `seed` que não seja int nem None).
        ValueError: se faltar chave, algum valor for inválido, houver `agent_id` repetido ou o
            preço sugerido ultrapassar a faixa de int64.
    """
    if seed is not None:
        check_int(seed, "seed")
    market = _read_context(context)
    orders = []
    for agent in _read_agents(agents):
        profile = agent["profile"]
        if (market["round"] + agent["agent_id"]) % profile["interval_rounds"] != 0:
            continue
        key = f"{market['round']}:{agent['agent_id']}"
        rng = random.Random(key if seed is None else f"{seed}:{key}")
        preferred = "BUY" if rng.randrange(BPS_DENOMINATOR) < profile["buy_bias_bps"] else "SELL"
        other = "SELL" if preferred == "BUY" else "BUY"
        offset_bps = rng.randint(0, profile["price_margin_bps"])
        for side in (preferred, other):
            price = _price(market, side, offset_bps)
            cap = _max_qty(agent, side, price)
            if cap >= 1:
                orders.append({"agent_id": agent["agent_id"], "side": side,
                               "qty": rng.randint(1, cap), "price_minor": price})
                break
    return orders
