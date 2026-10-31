#pragma once
#include <ftxui/component/event.hpp>
#include <ftxui/dom/elements.hpp>
#include <string>
#include <vector>
namespace mysong::tui {
enum class TipoDeRecurso { Fechado, Visualizacoes, Equalizador, Favoritas, Comandos };
struct EntradaDeRecurso {
  std::string identidade, titulo, detalhe;
  bool habilitada = true;
};
// Um painel de escolhas partilhado: só guarda valores e intenção, nunca toca
// banco, motor ou navegador. Os indices filtrados apontam para entradas suas,
// não para uma lista viva que outro fio pode alterar debaixo da eleição.
struct PainelDeRecursos {
  TipoDeRecurso tipo = TipoDeRecurso::Fechado;
  std::string titulo, instrucao, filtro, aviso;
  bool digitando = false;
  std::size_t indice_eleito = 0;
  std::vector<EntradaDeRecurso> entradas;
  std::vector<std::size_t> visiveis;
};
enum class PedidoDeRecurso { Nada, Fechar, Ativar, Aumentar, Diminuir, Retirar, Enfileirar, Zerar };
std::string texto_para_busca(std::string_view texto);
void filtra_recursos(PainelDeRecursos& painel);
void substitui_entradas(PainelDeRecursos& painel, std::vector<EntradaDeRecurso> entradas);
void abre_recursos(PainelDeRecursos& painel, TipoDeRecurso tipo, std::string titulo,
                   std::vector<EntradaDeRecurso> entradas, std::string instrucao);
const EntradaDeRecurso* recurso_eleito(const PainelDeRecursos& painel);
PedidoDeRecurso tecla_nos_recursos(PainelDeRecursos& painel, const ftxui::Event& tecla);
ftxui::Element elemento_dos_recursos(const PainelDeRecursos& painel, int largura, int altura);
}
