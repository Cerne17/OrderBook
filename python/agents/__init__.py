"""
Estratégias externas do simulador de mercado de ações (EEL670 - Linguagens de Programação).

Implementação das funções expostas ao gerenciador C++ pelo módulo `agents_py`.
O C++ envia e recebe apenas dicts e listas; a validação e a lógica ficam neste pacote.

Funções públicas:
- generate_profile: gera o perfil de um agente a partir de estilo, ajustes e semente.
- suggest_orders: sugere as ordens dos agentes em uma rodada.
- compute_report: calcula o relatório final a partir dos negócios e das carteiras.

Módulos internos: styles (perfis e estilos), suggester, report e validation.
"""

from .styles import generate_profile
from .suggester import suggest_orders
from .report import compute_report

__all__ = ["generate_profile", "suggest_orders", "compute_report"]
