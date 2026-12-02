"""
Estilos dos agentes e perfis de comportamento.

Um perfil é um dict com quatro inteiros (`LIMITS`). Cada estilo define faixas
(mínimo, máximo) para cada parâmetro; ao criar um agente, um valor inteiro é
sorteado dentro de cada faixa com um gerador de números aleatórios com semente,
o que torna a simulação reprodutível.
"""

import random

from .validation import check_int, check_range, read_dict, read_int

# Faixa válida de cada parâmetro (inclusiva). A ordem das chaves define a ordem dos sorteios.
LIMITS = {
    # diferença percentual entre preço de compra e preço de venda, em bps (0,01%)
    "buy_bias_bps": (0, 10_000),
    # tamanho máximo do lote de ordens
    "max_lot": (1, 100),
    # número de rodadas entre ordens
    "interval_rounds": (1, 100),
    # margem de preço, em bps (0,01%)
    "price_margin_bps": (0, 1_000),
}

# Faixas de sorteio de cada estilo, com as mesmas chaves de LIMITS.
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


def read_profile(data, where):
    """Lê e valida um perfil vindo do C++ (todas as chaves de LIMITS, dentro das faixas)."""
    read_dict(data, where)
    profile = {}
    for name, (low, high) in LIMITS.items():
        value = read_int(data, name, where)
        profile[name] = check_range(value, f"{where}.{name}", low, high)
    return profile


def generate_profile(style, overrides, seed):
    """
    Gera o perfil de um agente a partir do estilo, dos ajustes e da semente.
    Args:
        style: nome do estilo ("conservador", "moderado" ou "agressivo"); ignora caixa e espaços.
        overrides: campos do perfil a substituir após o sorteio (pode ser vazio).
        seed: semente do gerador aleatório; mesma semente gera o mesmo perfil.
    Returns:
        dict: perfil do agente, com as chaves de `LIMITS`.
    Raises:
        TypeError: se `style` não for str, `seed` não for int ou `overrides` não for dict.
        ValueError: se o estilo for desconhecido, `seed` estiver fora da faixa de int64 ou
            algum ajuste for inválido.
    """
    # todos os argumentos são validados antes do sorteio (falha cedo, ordem fixa)
    if not isinstance(style, str):
        raise TypeError(f"'style' deve ser str, recebeu {type(style).__name__}")
    check_int(seed, "seed")
    if not isinstance(overrides, dict):
        raise TypeError(f"'overrides' deve ser dict, recebeu {type(overrides).__name__}")
    name = style.strip().lower()
    if name not in STYLES:
        raise ValueError(f"estilo desconhecido: '{name}' (válidos: {', '.join(STYLES)})")
    unknown = [key for key in overrides if key not in LIMITS]
    if unknown:
        raise ValueError(f"ajuste desconhecido: {unknown} (válidos: {', '.join(LIMITS)})")

    rng = random.Random(seed)
    profile = {key: rng.randint(low, high) for key, (low, high) in STYLES[name].items()}
    profile.update(overrides)
    for key, (low, high) in LIMITS.items():
        check_range(profile[key], key, low, high)
    return profile
