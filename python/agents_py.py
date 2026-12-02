"""
Módulo importado pelo gerenciador C++ via pybind11 com `import agents_py`.

Expõe as três funções chamadas pelo C++; a implementação fica no pacote `agents`.
Nenhuma delas guarda estado entre chamadas.
"""

from agents import compute_report, generate_profile, suggest_orders

__all__ = ["generate_profile", "suggest_orders", "compute_report"]
