#pragma once
#include "nucleo/tocador.hpp"
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>

namespace mysong::tui {
// A eleição pertence ao retracto PINTADO, não á fila viva. Uma batida pode
// consumir a primeira prioridade antes de o Delete chegar; a revisão evita
// que o segundo pedido seja retirado por herdar o mesmo indice.
struct PainelDasPrioridades {
  bool aberto = false;
  std::size_t indice_do_pedido = 0;
  nucleo::RetractoDasPrioridades retracto;
  std::string aviso;
};
enum class PedidoDasPrioridades { Nada, Fechar, Retirar, Limpar };
void atualiza_prioridades(PainelDasPrioridades& painel, nucleo::RetractoDasPrioridades retracto);
PedidoDasPrioridades tecla_nas_prioridades(PainelDasPrioridades& painel, const ftxui::Event& tecla);
ftxui::Element painel_de_prioridades(const PainelDasPrioridades& painel, int largura, int altura);
}
