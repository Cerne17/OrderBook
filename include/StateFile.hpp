/*
Gravação e leitura do estado do mercado em arquivo TXT.

Declara saveState e loadState e documenta o formato do arquivo.
*/

#pragma once

#include <string>

#include "MarketState.hpp"

// Persistência do estado em TXT, só com fluxos de arquivo de C++.
//
// Formato (uma entidade por linha, campos separados por espaço):
//   MARKETSIM 2
//   ASSET <ticker> <referencia> <tick>
//   COUNTERS <rodada> <prox_participante> <prox_ordem> <prox_negocio> <ultima_semente>
//   PARTICIPANTS <n>
//   P <id> "<nome>" MANUAL <caixa_livre> <caixa_res> <acoes_livres> <acoes_res> <patr_inicial>
//   P <id> "<nome>" AGENT  ...mesmos campos... <estilo> <semente> <bias> <lote> <intervalo> <margem>
//   ORDERS <n> <prox_sequencia>
//   O <id> <participante> <BUY|SELL> <preco> <qtd_original> <qtd_pendente> <sequencia>
//   TRADES <n>
//   T <id> <rodada> <ordem_compra> <ordem_venda> <comprador> <vendedor> <agressor> <qtd> <preco>
//   END

// Grava em "<path>.tmp" e renomeia sobre o destino (troca atômica).
// Lança std::runtime_error se a gravação ou a troca falhar; o destino anterior fica intacto.
void saveState(const MarketState &state, const std::string &path);

// Lê o arquivo para um MarketState novo e o valida antes de devolvê-lo; a sessão só deve
// ser substituída com o resultado. Lança std::runtime_error se não abrir o arquivo e
// std::invalid_argument ou std::overflow_error se o conteúdo for malformado ou inconsistente.
MarketState loadState(const std::string &path);
