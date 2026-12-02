"""
Módulo importado pelo gerenciador C++ via pybind11 com `import agents_py`.

Expõe as três funções chamadas pelo C++; a implementação fica no pacote `agents`.
Nenhuma delas guarda estado entre chamadas.
"""

from agents.report import compute_report
from agents.styles import generate_profile
from agents.suggester import suggest_orders
