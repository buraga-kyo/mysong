#pragma once
#include "tui/ajuda.hpp"
#include <optional>
namespace mysong::tui {
// A ajuda e a paleta lêem as MESMAS descrições. A paleta só expõe entradas
// que podem ser executadas por uma tecla sem ambiguidade. O despacho continua
// nos manipuladores de contexto, incluindo suas confirmações e guardas.
struct ComandoRegistrado {
  std::string grupo, atalho, descricao;
  std::optional<ftxui::Event> tecla;
};
struct ContextoDaPaleta { bool faixa_local = false, lista = false, download = false, catalogo = false; };
bool comando_disponivel(const ComandoRegistrado& comando, const ContextoDaPaleta& contexto);
const std::vector<ComandoRegistrado>& catalogo_de_comandos();
}
