#include <doctest/doctest.h>
#include <future>
#include <stdexcept>
#include <ftxui/dom/node.hpp>
#include <ftxui/screen/screen.hpp>
#include "nucleo/capa.hpp"
#include "tui/carregamento.hpp"
#include "tui/miniaturas.hpp"
#include "tui/menu_contexto.hpp"

namespace tui = mysong::tui;
namespace nucleo = mysong::nucleo;

TEST_CASE("loading ASCII anima no mesmo espaço e suporta a miniatura e a janela estreita") {
  for (const auto& medida : std::vector<std::pair<std::size_t, std::size_t>>{{1,1},{8,3},{40,12},{0,4},{20,0},{500,300}}) {
    const auto primeiro = tui::quadro_do_carregamento(medida.first, medida.second, 0);
    const auto repetido = tui::quadro_do_carregamento(medida.first, medida.second, 0);
    const auto seguinte = tui::quadro_do_carregamento(medida.first, medida.second, 5);
    CHECK(primeiro.celulas.size() == primeiro.largura * primeiro.altura);
    CHECK(primeiro.largura <= 256);
    CHECK(primeiro.altura <= 128);
    bool mudou = false;
    for (std::size_t indice_da_cella = 0; indice_da_cella < primeiro.celulas.size(); ++indice_da_cella) {
      const auto& cella = primeiro.celulas[indice_da_cella];
      CHECK(cella.glifo == repetido.celulas[indice_da_cella].glifo);
      CHECK(cella.glifo.size() == 1);
      CHECK(cella.glifo[0] >= 32);
      CHECK(cella.glifo[0] < 127);
      mudou |= cella.glifo != seguinte.celulas[indice_da_cella].glifo;
    }
    if (primeiro.largura >= 8 && primeiro.altura >= 3) CHECK(mudou);
  }
  auto tela = ftxui::Screen::Create(ftxui::Dimension::Fixed(40), ftxui::Dimension::Fixed(12));
  ftxui::Render(tela, tui::elemento_do_carregamento(40, 12, 4));
  CHECK(tela.ToString().find("PREPARANDO CAPA") != std::string::npos);
}

TEST_CASE("a galeria prepara a capa sem bloquear a tela e deduplica pedidos iguais") {
  std::promise<void> iniciou;
  std::promise<void> liberar;
  auto liberacao = liberar.get_future().share();
  auto inicio = iniciou.get_future();
  nucleo::Galeria galeria(false, [&](const auto&, auto, auto, bool) {
    iniciou.set_value();
    liberacao.wait();
    nucleo::CapaPintada capa;
    capa.achada = true;
    return capa;
  });
  galeria.inicia_em_segundo_plano();
  CHECK_FALSE(galeria.capa("/album/faixa.mp3", 40, 12).achada);
  const auto estado = inicio.wait_for(std::chrono::seconds(2));
  CHECK(estado == std::future_status::ready);
  CHECK(galeria.pendente("/album/faixa.mp3", 40, 12));
  CHECK_FALSE(galeria.capa("/album/faixa.mp3", 40, 12).achada);
  CHECK(galeria.tem_pedidos());
  liberar.set_value();
  galeria.encerra();
  CHECK_FALSE(galeria.tem_pedidos());
  CHECK(galeria.capa("/album/faixa.mp3", 40, 12).achada);
  CHECK(galeria.quantos_renders() == 1);
  CHECK(galeria.revisao() == 1);
}

TEST_CASE("novo tamanho descarta a espera antiga sem publicar uma capa no tamanho errado") {
  std::promise<void> iniciou;
  std::promise<void> liberar;
  auto liberacao = liberar.get_future().share();
  auto inicio = iniciou.get_future();
  nucleo::Galeria galeria(false, [&](const auto&, auto, auto, bool) {
    iniciou.set_value();
    liberacao.wait();
    return nucleo::CapaPintada{};
  });
  galeria.inicia_em_segundo_plano();
  galeria.capa("/album/faixa.mp3", 1, 3);
  CHECK(inicio.wait_for(std::chrono::seconds(2)) == std::future_status::ready);
  for (std::size_t largura = 2; largura <= 40; ++largura) galeria.capa("/album/faixa.mp3", largura, 3);
  CHECK_FALSE(galeria.pendente("/album/faixa.mp3", 2, 3));
  CHECK(galeria.pendente("/album/faixa.mp3", 40, 3));
  galeria.descarta_pedidos();
  CHECK_FALSE(galeria.pendente("/album/faixa.mp3", 40, 3));
  CHECK(galeria.pendente("/album/faixa.mp3", 1, 3));
  liberar.set_value();
  galeria.encerra();
  CHECK_FALSE(galeria.tem_pedidos());
  CHECK(galeria.revisao() == 1);
}

TEST_CASE("falha da conversao termina o loading e guarda a ausencia da imagem") {
  std::promise<void> iniciou;
  auto inicio = iniciou.get_future();
  nucleo::Galeria galeria(false, [&](const auto&, auto, auto, bool) -> nucleo::CapaPintada {
    iniciou.set_value();
    throw std::runtime_error("imagem recusada");
  });
  galeria.inicia_em_segundo_plano();
  galeria.capa("/album/faixa.mp3", 40, 12);
  CHECK(inicio.wait_for(std::chrono::seconds(2)) == std::future_status::ready);
  galeria.encerra();
  CHECK_FALSE(galeria.tem_pedidos());
  CHECK_FALSE(galeria.capa("/album/faixa.mp3", 40, 12).achada);
  CHECK(galeria.revisao() == 1);
}

TEST_CASE("o menu preserva as miniaturas que nao cobre e a capa do outro painel") {
  tui::MenuDeContexto menu;
  tui::abre_o_menu(menu, 0, "Musica", {{1,"Da manhã",2}});
  const auto medida = tui::medida_do_menu(menu);
  const auto canto = tui::ancora_do_menu({9,68,1,3}, medida, 140, 40);
  const tui::Rectangulo area_do_menu{static_cast<std::size_t>(canto.x), static_cast<std::size_t>(canto.y), medida.largura, medida.altura};
  CHECK_FALSE(tui::rectangulos_se_cruzam({0,4,8,3}, area_do_menu));
  CHECK_FALSE(tui::rectangulos_se_cruzam({80,1,40,12}, area_do_menu));
  CHECK(tui::rectangulos_se_cruzam({9,4,8,3}, area_do_menu));
  tui::ReconciliadorDeMiniaturas reconciliador;
  const std::vector<tui::MiniaturaDaLista> imagens{{"capa", "/album/capa.png", {0,4,8,3},0}};
  CHECK(reconciliador.atualiza(imagens).size() == 1);
  CHECK(reconciliador.atualiza(imagens).empty());
  CHECK_FALSE(tui::rectangulos_se_cruzam({0,0,0,0}, area_do_menu));
}

#include "tui/apresentacao_das_imagens.hpp"

TEST_CASE("a imagem so sai do loading depois de preparada e desenhada na medida atual") {
  tui::ApresentacaoDasImagens apresentacao;
  const auto geracao = apresentacao.deseja(140, 40, "capa A");
  apresentacao.confirma_desenho(geracao);
  CHECK_FALSE(apresentacao.pode_publicar(geracao, 140, 40, false, true));
  apresentacao.confirma_preparo(geracao, true);
  CHECK(apresentacao.precisa_apresentar(geracao));
  CHECK_FALSE(apresentacao.pode_publicar(geracao, 140, 40, false, true));
  apresentacao.confirma_desenho(geracao);
  CHECK(apresentacao.pode_publicar(geracao, 140, 40, false, true));
  CHECK_FALSE(apresentacao.pode_publicar(geracao, 141, 40, false, true));
  CHECK_FALSE(apresentacao.pode_publicar(geracao, 140, 40, true, true));
  CHECK_FALSE(apresentacao.pode_publicar(geracao, 140, 40, false, false));
  apresentacao.confirma_envio(geracao, false);
  CHECK(apresentacao.pode_publicar(geracao, 140, 40, false, true));
  apresentacao.confirma_envio(geracao, true);
  CHECK_FALSE(apresentacao.precisa_apresentar(geracao));
  CHECK_FALSE(apresentacao.pode_publicar(geracao, 140, 40, false, true));
  CHECK(apresentacao.deseja(140, 40, "capa A") == geracao);
  CHECK_FALSE(apresentacao.precisa_apresentar(geracao));
}

TEST_CASE("confirmação atrasada nao publica a imagem depois de outro redimensionamento") {
  tui::ApresentacaoDasImagens apresentacao;
  const auto antiga = apresentacao.deseja(140, 40, "capa A");
  apresentacao.confirma_preparo(antiga, true);
  const auto atual = apresentacao.deseja(160, 45, "capa A");
  apresentacao.confirma_preparo(antiga, true);
  apresentacao.confirma_desenho(antiga);
  apresentacao.confirma_envio(antiga, true);
  CHECK_FALSE(apresentacao.precisa_apresentar(atual));
  CHECK_FALSE(apresentacao.pode_publicar(antiga, 140, 40, false, true));
  apresentacao.confirma_preparo(atual, true);
  apresentacao.confirma_desenho(atual);
  CHECK(apresentacao.pode_publicar(atual, 160, 45, false, true));
  apresentacao.invalida();
  CHECK_FALSE(apresentacao.pode_publicar(atual, 160, 45, false, true));
  const auto retorno = apresentacao.deseja(160, 45, "capa A");
  CHECK(retorno > atual);
  apresentacao.confirma_preparo(retorno, true);
  apresentacao.confirma_desenho(retorno);
  CHECK(apresentacao.pode_publicar(retorno, 160, 45, false, true));
}

TEST_CASE("janela sem area nao agenda uma tarefa de apresentacao infinita") {
  tui::ApresentacaoDasImagens apresentacao;
  const auto geracao = apresentacao.deseja(0, 0, "capa A");
  apresentacao.confirma_preparo(geracao, true);
  apresentacao.confirma_desenho(geracao);
  CHECK_FALSE(apresentacao.precisa_apresentar(geracao));
}

TEST_CASE("preparo assincrono nao confunde capas diferentes na mesma pasta") {
  std::promise<void> terminou_segunda;
  auto segunda = terminou_segunda.get_future();
  std::vector<std::string> convertidas;
  nucleo::Galeria galeria(false, [&](const auto& faixa, auto, auto, bool) {
    convertidas.push_back(faixa.string());
    if (convertidas.size() == 2) terminou_segunda.set_value();
    nucleo::CapaPintada capa;
    capa.achada = true;
    return capa;
  });
  galeria.inicia_em_segundo_plano();
  galeria.capa("/album/primeira.mp3", 40, 12);
  galeria.capa("/album/segunda.mp3", 40, 12);
  CHECK(segunda.wait_for(std::chrono::seconds(2)) == std::future_status::ready);
  galeria.encerra();
  CHECK(convertidas == std::vector<std::string>{"/album/primeira.mp3", "/album/segunda.mp3"});
  REQUIRE(galeria.pronta("/album/primeira.mp3", 40, 12));
  REQUIRE(galeria.pronta("/album/segunda.mp3", 40, 12));
  CHECK(galeria.consulta("/album/primeira.mp3", 40, 12) != galeria.consulta("/album/segunda.mp3", 40, 12));
  CHECK(galeria.consulta("/album/primeira.mp3", 60, 12) == nullptr);
}
