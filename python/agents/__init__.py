"""
Estratégias externas do simulador de mercado de ações (EEL670 - Linguagens de Programação).

Pacote importado pelo gerenciador C++ via pybind11 com `import agents`.
O C++ envia e recebe apenas dicts; a validação e a lógica ficam neste pacote.

Módulos:
- profile: `Profile`, parâmetros de comportamento de um agente.
- styles: estilos (Conservador, Moderado, Agressivo) e `StyleRegistry`.
- validation: `Side` e `FieldReader`, validação de dados vindos do C++.
- market: `MarketContext`, `AgentView`, `Suggestion`.
- report: relatório final da simulação.
- suggester: `OrderSuggester`, sugestão de ordens a cada rodada.

Funções de entrada:
- generate_profile: gera o perfil de um agente a partir de estilo, ajustes e semente.
- suggest_orders: sugere as ordens dos agentes em uma rodada.
- compute_report: calcula o relatório final a partir dos negócios e das carteiras.
"""

import random
from typing import Optional

from .profile import Profile
from .validation import FieldReader, Side
from .styles import Conservador, Moderado, Agressivo, StyleRegistry, StyleStrategy
from .market import AgentView, MarketContext, Suggestion
from .suggester import OrderSuggester
from .report import ParticipantResult, PortfolioView, Report, ReportCalculator, TradeRecord

def generate_profile(style: str, overrides: dict, seed: int) -> dict:
    """
    Gera o perfil de um agente a partir do estilo, dos ajustes e da semente.
    Args:
        style: nome do estilo ("conservador", "moderado" ou "agressivo"); ignora caixa e espaços.
        overrides: campos do perfil a substituir após o sorteio (pode ser vazio).
        seed: semente do gerador aleatório; mesma semente gera o mesmo perfil.
    Returns:
        dict: perfil do agente, com as chaves de `Profile.LIMITS`.
    Raises:
        TypeError: se `style` não for str, `seed` não for int ou `overrides` não for dict.
        ValueError: se o estilo for desconhecido, `seed` estiver fora da faixa de int64 ou
            algum ajuste for inválido.
    """
    # todos os argumentos são validados antes do sorteio (falha cedo, ordem fixa)
    if not isinstance(style, str):
        raise TypeError(f"'style' deve ser str, recebeu {type(style).__name__}")
    FieldReader.require_int(seed, "seed")
    if not isinstance(overrides, dict):
        raise TypeError(f"'overrides' deve ser dict, recebeu {type(overrides).__name__}")
    strategy = StyleRegistry.resolve(style.strip().lower())
    # geração do agente
    profile = strategy.draw_profile(random.Random(seed))
    # customização do agente gerado com base no dicionario recebido
    return profile.with_overrides(overrides).to_dict()

def suggest_orders(context: dict, agents: list, seed: Optional[int] = None) -> list:
    """
    Sugere as ordens dos agentes em uma rodada.
    Args:
        context: estado do mercado (chaves de `MarketContext`).
        agents: lista de dicts com `agent_id`, `profile`, `cash_free_minor` e `shares_free`.
        seed: semente da rodada (opcional); mesma entrada e mesma semente geram as mesmas ordens.
    Returns:
        list[dict]: ordens com `agent_id`, `side`, `qty` e `price_minor`; agentes que não
            atuam na rodada ou não conseguem operar não geram ordem.
    Raises:
        TypeError: se algum campo tiver tipo errado (inclui `seed` que não seja int nem None).
        ValueError: se faltar chave, algum valor for inválido ou houver `agent_id` repetido.
    """
    if seed is not None:
        FieldReader.require_int(seed, "seed")
    market = MarketContext.from_dict(context)
    views = AgentView.parse_list(agents)
    return [suggestion.to_dict() for suggestion in OrderSuggester.suggest_all(market, views, seed)]


def compute_report(trades: list, portfolios: list, last_price_minor: Optional[int] = None) -> dict:
    """
    Calcula o relatório final da simulação.
    Args:
        trades: lista de dicts com `qty`, `price_minor` e `trade_id` (pode ser vazia).
        portfolios: lista de dicts com `participant_id`, `cash_total_minor`, `shares_total`
            e `initial_equity_minor`.
        last_price_minor: preço de avaliação das carteiras (opcional). Sem ele, usa o preço do
            último negócio; sem negócios, usa 0.
    Returns:
        dict: `volume`, `vwap_minor` (None sem negócios) e `participants` (`participant_id`,
            `equity_minor` e `change_minor`, na ordem de `portfolios`).
    Raises:
        TypeError: se algum campo tiver tipo errado.
        ValueError: se faltar chave, algum valor for inválido, houver ids repetidos, o preço
            for negativo ou algum resultado sair da faixa de int64.
    """
    records = TradeRecord.parse_list(trades)
    views = PortfolioView.parse_list(portfolios)
    if last_price_minor is not None:
        if FieldReader.require_int(last_price_minor, "last_price_minor") < 0:
            raise ValueError(f"'last_price_minor' deve ser >= 0: {last_price_minor}")
    return ReportCalculator.build(records, views, last_price_minor).to_dict()


__all__ = [
    "Profile", # Profile
    "Side", "FieldReader", # Validation
    "StyleStrategy", "Conservador", "Moderado", "Agressivo", "StyleRegistry", # Styles
    "AgentView", "MarketContext", "Suggestion", # Market
    "OrderSuggester", # Suggester
    "TradeRecord", "PortfolioView", "ParticipantResult", "Report", "ReportCalculator", # Report
    ]