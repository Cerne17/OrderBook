"""
Relatório final da simulação.

O C++ envia os negócios executados e a carteira final de cada participante; o
relatório avalia cada carteira a mercado, pelo último preço, e calcula a variação
do patrimônio em relação ao patrimônio inicial, além do volume e do VWAP.
"""

from .validation import check_int, read_dict, read_int, read_items, read_list


def compute_report(trades, portfolios, last_price_minor):
    """
    Calcula o relatório final da simulação.
    Args:
        trades: lista de dicts com `qty` e `price_minor` (pode ser vazia).
        portfolios: lista de dicts com `participant_id`, `cash_total_minor`, `shares_total`
            e `initial_equity_minor`.
        last_price_minor: preço de avaliação enviado pelo C++; sem negócios, é a referência.
    Returns:
        dict: `volume`, `vwap_minor` (preço médio ponderado por quantidade, arredondado ao
            centavo; None sem negócios) e `participants` (`participant_id`, `equity_minor` e
            `change_minor`, na ordem de `portfolios`).
    Raises:
        TypeError: se algum campo tiver tipo errado.
        ValueError: se faltar chave, algum valor for inválido, houver ids repetidos, o preço
            for negativo ou algum resultado sair da faixa de int64.
    """
    read_list(trades, "trades")
    read_items(portfolios, "portfolios", "participant_id")
    if check_int(last_price_minor, "last_price_minor") < 0:
        raise ValueError(f"'last_price_minor' deve ser >= 0: {last_price_minor}")

    volume = 0
    total = 0
    for index, trade in enumerate(trades):
        where = f"trades[{index}]"
        read_dict(trade, where)
        qty = read_int(trade, "qty", where, minimum=1)
        price = read_int(trade, "price_minor", where, minimum=1)
        volume += qty
        total += qty * price

    check_int(volume, "volume")
    vwap = None
    if volume:
        vwap = (total + volume // 2) // volume  # centavo mais próximo, só com inteiros

    participants = []
    for index, portfolio in enumerate(portfolios):
        where = f"portfolios[{index}]"
        participant_id = portfolio["participant_id"]
        cash = read_int(portfolio, "cash_total_minor", where, minimum=0)
        shares = read_int(portfolio, "shares_total", where, minimum=0)
        initial = read_int(portfolio, "initial_equity_minor", where, minimum=0)
        equity = check_int(cash + shares * last_price_minor, f"equity_minor[{participant_id}]")
        change = check_int(equity - initial, f"change_minor[{participant_id}]")
        participants.append({"participant_id": participant_id, "equity_minor": equity,
                             "change_minor": change})
    return {"volume": volume, "vwap_minor": vwap, "participants": participants}
