"""
Estilos dos agentes e perfis de comportamento.

Um perfil é um dict com quatro inteiros. Cada estilo define faixas
(mínimo, máximo) para cada parâmetro; ao criar um agente, um valor inteiro é
sorteado dentro de cada faixa com um gerador de números aleatórios com semente,
o que torna a simulação reprodutível.
"""

import random

# Faixas de sorteio de cada estilo:
# - buy_bias_bps: probabilidade de compra, em bps (0,01%)
# - max_lot: tamanho máximo do lote de ordens
# - interval_rounds: número de rodadas entre ordens
# - price_margin_bps: desvio máximo do preço em relação à referência, em bps (0,01%)
STYLES = {
    "conservador": {
        "buy_bias_bps": (4_000, 6_000),
        "max_lot": (1, 10),
        "interval_rounds": (5, 10),
        "price_margin_bps": (10, 100),
    },
    "moderado": {
        "buy_bias_bps": (3_500, 6_500),
        "max_lot": (5, 30),
        "interval_rounds": (2, 5),
        "price_margin_bps": (50, 300),
    },
    "agressivo": {
        "buy_bias_bps": (2_000, 8_000),
        "max_lot": (20, 100),
        "interval_rounds": (1, 2),
        "price_margin_bps": (200, 1_000),
    },
}


def generate_profile(style, overrides, seed):
    """
    Gera o perfil de um agente a partir do estilo, dos ajustes e da semente.
    Args:
        style: nome do estilo ("conservador", "moderado" ou "agressivo").
        overrides: campos do perfil a substituir após o sorteio (pode ser vazio).
        seed: semente do gerador aleatório; mesma semente gera o mesmo perfil.
    Returns:
        dict: perfil do agente, com as mesmas chaves das faixas de `STYLES`.
    """
    rng = random.Random(seed)
    profile = {key: rng.randint(low, high) for key, (low, high) in STYLES[style].items()}
    profile.update(overrides)
    return profile
