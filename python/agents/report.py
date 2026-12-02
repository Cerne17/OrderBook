"""
Relatório final da simulação.

O C++ envia os negócios executados e a carteira final de cada participante; o
relatório avalia cada carteira a mercado, pelo último preço, e calcula a variação
do patrimônio em relação ao patrimônio inicial, além do volume e do VWAP.
"""

from .validation import (INT64_MAX, INT64_MIN, check_int, read_int, read_items)


def _check_int64(value, name):
    # Resultados voltam ao C++: estouro deve falhar de forma explícita, não truncar.
    if not INT64_MIN <= value <= INT64_MAX:
        raise ValueError(f"'{name}' fora da faixa de int64: {value}")
    return value


def compute_report(trades, portfolios, last_price_minor=None):
    """
    Calcula o relatório final da simulação.
    Args:
        trades: lista de dicts com `qty`, `price_minor` e `trade_id` (pode ser vazia); outras
            chaves são ignoradas.
        portfolios: lista de dicts com `participant_id`, `cash_total_minor`, `shares_total`
            e `initial_equity_minor`.
        last_price_minor: preço de avaliação das carteiras (opcional). Sem ele, usa o preço do
            negócio de maior `trade_id`; sem negócios, usa 0.
    Returns:
        dict: `volume`, `vwap_minor` (preço médio ponderado por quantidade, arredondado ao
            centavo; None sem negócios) e `participants` (`participant_id`, `equity_minor` e
            `change_minor`, na ordem de `portfolios`).
    Raises:
        TypeError: se algum campo tiver tipo errado.
        ValueError: se faltar chave, algum valor for inválido, houver ids repetidos, o preço
            for negativo ou algum resultado sair da faixa de int64.
    """
    read_items(trades, "trades", "trade_id")
    read_items(portfolios, "portfolios", "participant_id")
    if last_price_minor is not None and check_int(last_price_minor, "last_price_minor") < 0:
        raise ValueError(f"'last_price_minor' deve ser >= 0: {last_price_minor}")

    records = []
    for index, trade in enumerate(trades):
        where = f"trades[{index}]"
        records.append((read_int(trade, "trade_id", where, minimum=1),
                        read_int(trade, "qty", where, minimum=1),
                        read_int(trade, "price_minor", where, minimum=1)))

    volume = _check_int64(sum(qty for _, qty, _ in records), "volume")
    vwap = None
    if records:
        total = sum(qty * price for _, qty, price in records)
        vwap = (total + volume // 2) // volume  # centavo mais próximo, só com inteiros
    if last_price_minor is not None:
        mark_price = last_price_minor
    elif records:
        mark_price = max(records)[2]  # maior trade_id
    else:
        mark_price = 0

    participants = []
    for index, portfolio in enumerate(portfolios):
        where = f"portfolios[{index}]"
        participant_id = portfolio["participant_id"]
        cash = read_int(portfolio, "cash_total_minor", where, minimum=0)
        shares = read_int(portfolio, "shares_total", where, minimum=0)
        initial = read_int(portfolio, "initial_equity_minor", where, minimum=0)
        equity = _check_int64(cash + shares * mark_price, f"equity_minor[{participant_id}]")
        change = _check_int64(equity - initial, f"change_minor[{participant_id}]")
        participants.append({"participant_id": participant_id, "equity_minor": equity,
                             "change_minor": change})
    return {"volume": volume, "vwap_minor": vwap, "participants": participants}
