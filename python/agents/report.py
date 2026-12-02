"""
Relatório final da simulação.

O C++ envia os negócios executados e a carteira final de cada participante; o
relatório avalia cada carteira a mercado, pelo último preço, e calcula a variação
do patrimônio em relação ao patrimônio inicial, além do volume e do VWAP.
"""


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
    """
    volume = 0
    total = 0
    for trade in trades:
        volume += trade["qty"]
        total += trade["qty"] * trade["price_minor"]

    vwap = None
    if volume:
        vwap = (total + volume // 2) // volume  # centavo mais próximo, só com inteiros

    participants = []
    for portfolio in portfolios:
        equity = portfolio["cash_total_minor"] + portfolio["shares_total"] * last_price_minor
        participants.append({"participant_id": portfolio["participant_id"],
                             "equity_minor": equity,
                             "change_minor": equity - portfolio["initial_equity_minor"]})
    return {"volume": volume, "vwap_minor": vwap, "participants": participants}
