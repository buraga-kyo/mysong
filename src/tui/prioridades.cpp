#include "tui/prioridades.hpp"
#include "tui/tokens.hpp"
#include <algorithm>
#include <utility>
#include <filesystem>

namespace mysong::tui {
namespace {
ftxui::Color cor_do_painel(std::string_view valor) {
  const auto canais = tokens::rgb(valor);
  return ftxui::Color::RGB(canais.r, canais.g, canais.b);
}
}
void atualiza_prioridades(PainelDasPrioridades& painel, nucleo::RetractoDasPrioridades retracto) {
  // Segue o CAMINHO eleito quando a frente da fila anda. Não se conserva só o
  // numero, que passaria a apontar a outra musica depois de consumir a primeira.
  std::string caminho_eleito;
  if (painel.indice_do_pedido < painel.retracto.caminhos.size())
    caminho_eleito = painel.retracto.caminhos[painel.indice_do_pedido];
  painel.retracto = std::move(retracto);
  const auto encontrado = std::find(painel.retracto.caminhos.begin(), painel.retracto.caminhos.end(), caminho_eleito);
  if (encontrado != painel.retracto.caminhos.end())
    painel.indice_do_pedido = static_cast<std::size_t>(encontrado - painel.retracto.caminhos.begin());
  else if (painel.retracto.caminhos.empty()) painel.indice_do_pedido = 0;
  else painel.indice_do_pedido = std::min(painel.indice_do_pedido, painel.retracto.caminhos.size() - 1);
}
PedidoDasPrioridades tecla_nas_prioridades(PainelDasPrioridades& painel, const ftxui::Event& tecla) {
  using ftxui::Event;
  if (tecla == Event::Escape || tecla == Event::Character('U') || tecla == Event::Character('q'))
    return PedidoDasPrioridades::Fechar;
  if (tecla == Event::ArrowUp || tecla == Event::Character('k')) {
    if (painel.indice_do_pedido > 0) --painel.indice_do_pedido;
  } else if (tecla == Event::ArrowDown || tecla == Event::Character('j')) {
    if (painel.indice_do_pedido + 1 < painel.retracto.caminhos.size()) ++painel.indice_do_pedido;
  } else if (tecla == Event::Delete && !painel.retracto.caminhos.empty())
    return PedidoDasPrioridades::Retirar;
  else if (tecla == Event::Character('C')) return PedidoDasPrioridades::Limpar;
  return PedidoDasPrioridades::Nada;
}
ftxui::Element painel_de_prioridades(const PainelDasPrioridades& painel, int largura, int altura) {
  using namespace ftxui;
  if (largura <= 0 || altura <= 0) return emptyElement();
  Elements linhas;
  linhas.push_back(text(" TOCAR A SEGUIR · " + std::to_string(painel.retracto.caminhos.size()) + " pendentes") | bold | color(cor_do_painel(tokens::glow_ice)));
  linhas.push_back(separator());
  linhas.push_back(text(painel.retracto.tocando_prioridade
      ? " A faixa corrente vem de um pedido; o percurso de origem foi preservado."
      : " Pedidos na ordem de chegada, sem reorganizar o álbum.") | dim);
  const std::size_t vagas = static_cast<std::size_t>(std::max(0, altura - 7));
  const std::size_t primeira_linha = vagas && painel.indice_do_pedido >= vagas
      ? painel.indice_do_pedido - vagas + 1 : 0;
  if (painel.retracto.caminhos.empty()) linhas.push_back(text(" Nenhum pedido. Use u sobre uma faixa local."));
  for (std::size_t indice_do_pedido = primeira_linha;
       indice_do_pedido < painel.retracto.caminhos.size() && indice_do_pedido - primeira_linha < vagas;
       ++indice_do_pedido) {
    const auto nome_da_faixa = std::filesystem::path(painel.retracto.caminhos[indice_do_pedido]).filename().string();
    auto linha = text(" " + std::to_string(indice_do_pedido + 1) + ". " + nome_da_faixa);
    if (indice_do_pedido == painel.indice_do_pedido) linha = linha | inverted;
    linhas.push_back(std::move(linha));
  }
  linhas.push_back(filler());
  if (!painel.aviso.empty()) linhas.push_back(text(" " + painel.aviso));
  linhas.push_back(text(" ↑/↓: escolher  Delete: retirar  C: limpar pendentes  U/Esc: voltar") | dim);
  return vbox(std::move(linhas)) | size(WIDTH, EQUAL, largura) | size(HEIGHT, EQUAL, altura)
      | bgcolor(cor_do_painel(tokens::base)) | color(cor_do_painel(tokens::text_primary));
}
}
