#include "tui/recursos.hpp"
#include "tui/tokens.hpp"
#include <algorithm>
#include <cctype>
namespace mysong::tui {
std::string texto_para_busca(std::string_view texto) {
  std::string resultado;
  // Os acentos correntes do português em UTF-8 valem sua letra de base. Nunca
  // se aplica tolower a byte negativo nem se parte o caracter ao apagar texto.
  for (std::size_t indice_do_octeto = 0; indice_do_octeto < texto.size(); ++indice_do_octeto) {
    const auto octeto = static_cast<unsigned char>(texto[indice_do_octeto]);
    if (octeto == 0xc3 && indice_do_octeto + 1 < texto.size()) {
      const auto seguinte = static_cast<unsigned char>(texto[indice_do_octeto + 1]);
      char base = 0;
      if ((seguinte >= 0x80 && seguinte <= 0x85) || (seguinte >= 0xa0 && seguinte <= 0xa5)) base = 'a';
      else if (seguinte == 0x87 || seguinte == 0xa7) base = 'c';
      else if ((seguinte >= 0x88 && seguinte <= 0x8b) || (seguinte >= 0xa8 && seguinte <= 0xab)) base = 'e';
      else if ((seguinte >= 0x8c && seguinte <= 0x8f) || (seguinte >= 0xac && seguinte <= 0xaf)) base = 'i';
      else if ((seguinte >= 0x92 && seguinte <= 0x96) || (seguinte >= 0xb2 && seguinte <= 0xb6)) base = 'o';
      else if ((seguinte >= 0x99 && seguinte <= 0x9c) || (seguinte >= 0xb9 && seguinte <= 0xbc)) base = 'u';
      if (base) { resultado += base; ++indice_do_octeto; continue; }
    }
    resultado += static_cast<char>(octeto < 128 ? std::tolower(octeto) : octeto);
  }
  return resultado;
}
void filtra_recursos(PainelDeRecursos& painel) {
  painel.visiveis.clear();
  const auto termo = texto_para_busca(painel.filtro);
  for (std::size_t indice_da_entrada = 0; indice_da_entrada < painel.entradas.size(); ++indice_da_entrada) {
    const auto& entrada = painel.entradas[indice_da_entrada];
    const auto texto = texto_para_busca(entrada.titulo + " " + entrada.detalhe);
    if (texto.find(termo) != std::string::npos) painel.visiveis.push_back(indice_da_entrada);
  }
  painel.indice_eleito = painel.visiveis.empty() ? 0 : std::min(painel.indice_eleito, painel.visiveis.size() - 1);
}
void substitui_entradas(PainelDeRecursos& painel, std::vector<EntradaDeRecurso> entradas) {
  const auto* eleito = recurso_eleito(painel);
  const auto identidade = eleito ? eleito->identidade : std::string{};
  painel.entradas = std::move(entradas);
  filtra_recursos(painel);
  for (std::size_t indice_visivel = 0; indice_visivel < painel.visiveis.size(); ++indice_visivel)
    if (painel.entradas[painel.visiveis[indice_visivel]].identidade == identidade) {
      painel.indice_eleito = indice_visivel; break;
    }
}
void abre_recursos(PainelDeRecursos& painel, TipoDeRecurso tipo, std::string titulo,
                   std::vector<EntradaDeRecurso> entradas, std::string instrucao) {
  painel = PainelDeRecursos{};
  painel.tipo = tipo; painel.titulo = std::move(titulo); painel.entradas = std::move(entradas);
  painel.instrucao = std::move(instrucao); painel.digitando = tipo == TipoDeRecurso::Comandos;
  filtra_recursos(painel);
}
const EntradaDeRecurso* recurso_eleito(const PainelDeRecursos& painel) {
  if (painel.indice_eleito >= painel.visiveis.size()) return nullptr;
  const auto indice = painel.visiveis[painel.indice_eleito];
  return indice < painel.entradas.size() ? &painel.entradas[indice] : nullptr;
}
PedidoDeRecurso tecla_nos_recursos(PainelDeRecursos& painel, const ftxui::Event& tecla) {
  using ftxui::Event;
  if (tecla == Event::Escape) return PedidoDeRecurso::Fechar;
  if (tecla == Event::ArrowUp) {
    if (painel.indice_eleito > 0) --painel.indice_eleito;
  } else if (tecla == Event::ArrowDown) {
    if (painel.indice_eleito + 1 < painel.visiveis.size()) ++painel.indice_eleito;
  } else if (tecla == Event::Return) {
    const auto* entrada = recurso_eleito(painel);
    if (entrada && entrada->habilitada) return PedidoDeRecurso::Ativar;
    painel.aviso = "Esta ação não está disponível neste contexto.";
  } else if (tecla == Event::Tab && painel.tipo != TipoDeRecurso::Comandos) painel.digitando = !painel.digitando;
  else if (painel.digitando) {
    if (tecla == Event::Backspace && !painel.filtro.empty()) {
      do { const auto octeto = static_cast<unsigned char>(painel.filtro.back()); painel.filtro.pop_back();
        if ((octeto & 0xc0) != 0x80) break;
      } while (!painel.filtro.empty());
    } else if (tecla == Event::CtrlU) painel.filtro.clear();
    else if (tecla.is_character() && painel.filtro.size() + tecla.character().size() <= 256)
      painel.filtro += tecla.character();
    painel.indice_eleito = 0; filtra_recursos(painel);
  } else if (tecla == Event::Character('/')) painel.digitando = true;
  else if (tecla == Event::ArrowRight || tecla == Event::Character('+')) return PedidoDeRecurso::Aumentar;
  else if (tecla == Event::ArrowLeft || tecla == Event::Character('-')) return PedidoDeRecurso::Diminuir;
  else if (tecla == Event::Delete) return PedidoDeRecurso::Retirar;
  else if (tecla == Event::Character('u')) return PedidoDeRecurso::Enfileirar;
  else if (tecla == Event::Character('0')) return PedidoDeRecurso::Zerar;
  return PedidoDeRecurso::Nada;
}
ftxui::Element elemento_dos_recursos(const PainelDeRecursos& painel, int largura, int altura) {
  using namespace ftxui;
  if (largura <= 0 || altura <= 0) return emptyElement();
  Elements linhas{text(" " + painel.titulo) | bold, separator(),
      text(std::string(painel.digitando ? " BUSCAR: " : " Filtro: ") + painel.filtro + (painel.digitando ? "▏" : ""))};
  const auto vagas = static_cast<std::size_t>(std::max(0, altura - 7));
  const auto primeira = vagas && painel.indice_eleito >= vagas ? painel.indice_eleito - vagas + 1 : 0;
  for (std::size_t indice_visivel = primeira;
       indice_visivel < painel.visiveis.size() && indice_visivel - primeira < vagas; ++indice_visivel) {
    const auto& entrada = painel.entradas[painel.visiveis[indice_visivel]];
    auto linha = text(" " + entrada.titulo + " · " + entrada.detalhe);
    if (!entrada.habilitada) linha = linha | dim;
    if (indice_visivel == painel.indice_eleito) linha = linha | inverted;
    linhas.push_back(std::move(linha));
  }
  if (painel.visiveis.empty()) linhas.push_back(text(" Nenhum resultado."));
  linhas.push_back(filler()); linhas.push_back(text(" " + painel.aviso));
  linhas.push_back(text(" " + painel.instrucao) | dim);
  linhas.push_back(text(" / ou Tab: filtro   ↑/↓: escolher   Enter: executar   Esc: voltar") | dim);
  const auto fundo = tokens::rgb(tokens::base), tinta = tokens::rgb(tokens::text_primary);
  return vbox(std::move(linhas)) | size(WIDTH, EQUAL, largura) | size(HEIGHT, EQUAL, altura)
      | bgcolor(Color::RGB(fundo.r, fundo.g, fundo.b)) | color(Color::RGB(tinta.r, tinta.g, tinta.b));
}
}
