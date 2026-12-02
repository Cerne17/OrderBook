"""
Validação de dados recebidos do C++.

Os dicts vindos do gerenciador C++ não têm tipos garantidos. Estas funções
centralizam a checagem de presença, tipo e faixa, com mensagens de erro que
indicam o caminho do campo (ex.: "agents[0].profile.max_lot").
"""

# Faixa de int64: valores fora dela não cabem nos tipos do gerenciador C++.
INT64_MIN = -(2 ** 63)
INT64_MAX = 2 ** 63 - 1


def check_int(value, name):
    """Garante que `value` é int (bool é rejeitado) dentro da faixa de int64 e o devolve.

    Raises:
        TypeError: se não for int.
        ValueError: se estiver fora da faixa de int64.
    """
    # bool é subclasse de int: precisa ser rejeitado antes.
    if isinstance(value, bool) or not isinstance(value, int):
        raise TypeError(f"'{name}' deve ser int, recebeu {type(value).__name__}")
    if not INT64_MIN <= value <= INT64_MAX:
        raise ValueError(f"'{name}' fora da faixa de int64: {value}")
    return value


def check_range(value, name, low, high):
    """Como `check_int`, mas exige `low <= value <= high` (ValueError caso contrário)."""
    check_int(value, name)
    if not low <= value <= high:
        raise ValueError(f"'{name}' fora da faixa [{low}, {high}]: {value}")
    return value


def read_dict(value, name):
    """Garante que `value` é um dict. Levanta TypeError caso contrário."""
    if not isinstance(value, dict):
        raise TypeError(f"'{name}' deve ser dict, recebeu {type(value).__name__}")
    return value


def read_list(value, name):
    """Garante que `value` é uma list. Levanta TypeError caso contrário."""
    if not isinstance(value, list):
        raise TypeError(f"'{name}' deve ser list, recebeu {type(value).__name__}")
    return value


def read_key(data, key, where):
    """Devolve `data[key]`. Levanta ValueError se a chave não existir."""
    if key not in data:
        raise ValueError(f"chave obrigatória ausente em {where}: '{key}'")
    return data[key]


def read_int(data, key, where, minimum=None, optional=False):
    """Lê um int de `data[key]`.

    Args:
        data: dict já validado.
        key: chave do campo.
        where: caminho do dict, usado nas mensagens de erro.
        minimum: valor mínimo aceito (None = sem mínimo).
        optional: se True, aceita None (a chave continua obrigatória).
    Raises:
        TypeError: se não for int.
        ValueError: se faltar a chave ou o valor for menor que `minimum`.
    """
    value = read_key(data, key, where)
    if value is None and optional:
        return None
    name = f"{where}.{key}"
    check_int(value, name)
    if minimum is not None and value < minimum:
        raise ValueError(f"'{name}' deve ser >= {minimum}: {value}")
    return value


def read_str(data, key, where):
    """Lê uma str que não seja vazia nem só espaços."""
    value = read_key(data, key, where)
    name = f"{where}.{key}"
    if not isinstance(value, str):
        raise TypeError(f"'{name}' deve ser str, recebeu {type(value).__name__}")
    if not value.strip():
        raise ValueError(f"'{name}' não pode ser vazia")
    return value


def read_items(items, name, id_key):
    """Valida uma lista de dicts com `id_key` inteiro e único; devolve a lista.

    Raises:
        TypeError: se `items` não for list ou algum item não for dict.
        ValueError: se `id_key` faltar ou se repetir.
    """
    read_list(items, name)
    seen = set()
    for index, item in enumerate(items):
        where = f"{name}[{index}]"
        read_dict(item, where)
        item_id = read_int(item, id_key, where)
        if item_id in seen:
            raise ValueError(f"'{id_key}' duplicado: {item_id}")
        seen.add(item_id)
    return items
