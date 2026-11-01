// TRACTADO DA PROVA DO TOCAR A SEGUIR.
// Uma prioridade é desvio, não mudança da ordem do album. Os casos abaixo
// interrogam o caminho que realmente se torna corrente, a origem guardada e
// as chamadas do motor de mentira. Não abrem som, rede nem terminal.
#include <doctest/doctest.h>
#include "nucleo/fila.hpp"
#include "nucleo/tocador.hpp"
#include "aplicacao/acoes_de_reproducao.hpp"
#include "api/protocolo.hpp"
#include "api/jsonzinho.hpp"
#include "tui/prioridades.hpp"
#include "tui/commando.hpp"
#include <algorithm>
#include <utility>
#include <ftxui/dom/node.hpp>
#include <ftxui/screen/screen.hpp>

namespace {
using namespace mysong;
nucleo::Fila album() {
  nucleo::Fila fila;
  for (const auto& caminho : {"A", "B", "C", "D", "E"}) fila.junta(caminho);
  return fila;
}
class MotorDasPrioridades final : public nucleo::Motor {
 public:
  std::vector<std::string> tocadas;
  nucleo::Estado estado_actual = nucleo::Estado::Parado;
  bool fim_pendente = false;
  std::string caminho_recusado;
  bool tocar(const std::string& caminho) override {
    if (caminho == caminho_recusado) return false;
    tocadas.push_back(caminho);
    estado_actual = nucleo::Estado::Tocando;
    return true;
  }
  bool pausar() override { estado_actual = nucleo::Estado::Pausado; return true; }
  bool retomar() override { estado_actual = nucleo::Estado::Tocando; return true; }
  bool buscar(double) override { return true; }
  bool volume(int) override { return true; }
  double posicao() const override { return 0; }
  double duracao() const override { return 100; }
  nucleo::Estado estado() const override { return estado_actual; }
  void bombear() override { if (fim_pendente) estado_actual = nucleo::Estado::Parado; }
  bool consome_fim_natural() override { return std::exchange(fim_pendente, false); }
};
}

TEST_CASE("prioridades tocam em ordem de pedido e devolvem o percurso do album") {
  auto fila = album();
  const auto ordem_original = fila.todas();
  REQUIRE(fila.poe_na_prioridade(4));
  REQUIRE(fila.poe_na_prioridade(2));
  CHECK(fila.corrente() == "A");
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "E");
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "C");
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "B");
  CHECK_FALSE(fila.tocando_prioridade());
  CHECK(fila.todas() == ordem_original);
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "C");
}

TEST_CASE("prioridades rejeitam indice invalido e pedido pendente duplicado") {
  auto fila = album();
  CHECK_FALSE(fila.poe_na_prioridade(99));
  CHECK(fila.poe_na_prioridade(2));
  const auto revisao = fila.revisao_das_prioridades();
  CHECK_FALSE(fila.poe_na_prioridade(2));
  CHECK(fila.revisao_das_prioridades() == revisao);
  REQUIRE(fila.proxima());
  // A faixa já em curso não é pendente: pode ser pedida de novo explicitamente.
  CHECK(fila.poe_na_prioridade(2));
}

TEST_CASE("prioridades conservam a permutacao embaralhada e a origem do percurso") {
  auto fila = album();
  fila.embaralhar(true);
  const auto ordem_original = fila.ordem();
  REQUIRE(fila.poe_na_prioridade(ordem_original.back()));
  REQUIRE(fila.poe_na_prioridade(ordem_original[2]));
  REQUIRE(fila.proxima());
  REQUIRE(fila.proxima());
  REQUIRE(fila.proxima());
  CHECK(fila.indice() == ordem_original[1]);
  CHECK(fila.ordem() == ordem_original);
}

TEST_CASE("trocar embaralhamento durante prioridade preserva a origem") {
  auto fila = album();
  REQUIRE(fila.ir_para(1));
  REQUIRE(fila.poe_na_prioridade(4));
  REQUIRE(fila.proxima());
  fila.embaralhar(true);
  CHECK(fila.ordem().front() == 1);
  const auto proxima_no_sorteio = fila.ordem()[1];
  REQUIRE(fila.proxima());
  CHECK(fila.indice() == proxima_no_sorteio);
  CHECK_FALSE(fila.tocando_prioridade());
}

TEST_CASE("prioridades vencem repetir uma e depois devolvem a faixa de origem") {
  auto fila = album();
  fila.repetir(nucleo::Repeticao::Uma);
  REQUIRE(fila.poe_na_prioridade(4));
  REQUIRE(fila.poe_na_prioridade(3));
  REQUIRE(fila.avanca_apos_fim()); CHECK(fila.corrente() == "E");
  REQUIRE(fila.avanca_apos_fim()); CHECK(fila.corrente() == "D");
  REQUIRE(fila.avanca_apos_fim()); CHECK(fila.corrente() == "A");
  REQUIRE(fila.avanca_apos_fim()); CHECK(fila.corrente() == "A");
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "B");
  CHECK(fila.repeticao() == nucleo::Repeticao::Uma);
}

TEST_CASE("prioridade na ultima faixa retoma o percurso pela primeira") {
  for (auto modo : {nucleo::Repeticao::Nenhuma, nucleo::Repeticao::Todas}) {
    auto fila = album();
    fila.repetir(modo);
    REQUIRE(fila.ir_para(4));
    REQUIRE(fila.poe_na_prioridade(1));
    REQUIRE(fila.proxima()); CHECK(fila.corrente() == "B");
    REQUIRE(fila.proxima()); CHECK(fila.corrente() == "A");
    CHECK_FALSE(fila.tocando_prioridade());
  }
}

TEST_CASE("anterior volta da prioridade para a origem sem consumir pendentes") {
  auto fila = album();
  REQUIRE(fila.ir_para(1));
  REQUIRE(fila.poe_na_prioridade(4));
  REQUIRE(fila.poe_na_prioridade(3));
  REQUIRE(fila.proxima());
  REQUIRE(fila.anterior()); CHECK(fila.corrente() == "B");
  CHECK_FALSE(fila.tocando_prioridade());
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "D");
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "C");
}

TEST_CASE("eleicao explicita muda origem e limpar pendentes não interrompe prioridade") {
  auto fila = album();
  REQUIRE(fila.poe_na_prioridade(4));
  REQUIRE(fila.poe_na_prioridade(3));
  REQUIRE(fila.proxima());
  REQUIRE(fila.limpa_prioridades(fila.revisao_das_prioridades()));
  CHECK(fila.corrente() == "E");
  REQUIRE(fila.ir_para(1));
  CHECK_FALSE(fila.tocando_prioridade());
  REQUIRE(fila.poe_na_prioridade(4));
  REQUIRE(fila.proxima());
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "C");
}

TEST_CASE("remover prioridade exige a revisao exibida e não apaga outra musica") {
  auto fila = album();
  REQUIRE(fila.poe_na_prioridade(4));
  REQUIRE(fila.poe_na_prioridade(3));
  const auto revisao_antiga = fila.revisao_das_prioridades();
  REQUIRE(fila.proxima());
  CHECK_FALSE(fila.retira_da_prioridade(0, revisao_antiga));
  CHECK_FALSE(fila.limpa_prioridades(revisao_antiga));
  REQUIRE(fila.prioridades().size() == 1);
  CHECK(fila.prioridades().front() == 3);
  CHECK(fila.retira_da_prioridade(0, fila.revisao_das_prioridades()));
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "B");
}

TEST_CASE("renomear preserva prioridades e esvaziar remove toda referencia antiga") {
  auto fila = album();
  REQUIRE(fila.poe_na_prioridade(4));
  fila.muda_caminho("E", "novo nome");
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "novo nome");
  fila.esvazia();
  CHECK(fila.prioridades().empty());
  CHECK_FALSE(fila.tocando_prioridade());
  CHECK_FALSE(fila.proxima());
  fila.junta("outra");
  CHECK(fila.corrente() == "outra");
}

TEST_CASE("tocador encadeia prioridades pelo fim natural e não pela pausa") {
  MotorDasPrioridades motor;
  nucleo::Tocador tocador(motor);
  aplicacao::AcoesDeReproducao acoes(tocador);
  REQUIRE(acoes.tocar_lista({"A", "B", "C"}, 0));
  REQUIRE(acoes.tocar_a_seguir("C"));
  REQUIRE(acoes.tocar_a_seguir("de fora"));
  CHECK(motor.tocadas.size() == 1);
  REQUIRE(acoes.pausar());
  tocador.pulsa();
  CHECK(motor.tocadas.size() == 1);
  REQUIRE(acoes.retomar());
  motor.fim_pendente = true; tocador.pulsa(); CHECK(motor.tocadas.back() == "C");
  motor.fim_pendente = true; tocador.pulsa(); CHECK(motor.tocadas.back() == "de fora");
  motor.fim_pendente = true; tocador.pulsa(); CHECK(motor.tocadas.back() == "B");
  CHECK(tocador.prioridades().caminhos.empty());
  CHECK_FALSE(tocador.retracto().tocando_prioridade);
}

TEST_CASE("tocador preserva prioridades ao repetir a corrente e limpa ao trocar lista") {
  MotorDasPrioridades motor;
  nucleo::Tocador tocador(motor);
  REQUIRE(tocador.tocar_lista({"A", "B", "C"}, 0));
  REQUIRE(tocador.tocar_a_seguir("C"));
  REQUIRE(tocador.proxima());
  REQUIRE(tocador.tocar_corrente());
  REQUIRE(tocador.proxima()); CHECK(motor.tocadas.back() == "B");
  REQUIRE(tocador.tocar_a_seguir("A"));
  REQUIRE(tocador.tocar_lista({"X", "Y"}, 0));
  CHECK(tocador.prioridades().caminhos.empty());
  REQUIRE(tocador.proxima()); CHECK(motor.tocadas.back() == "Y");
}

TEST_CASE("prioridade recusada pelo motor não vira repeticao infinita") {
  MotorDasPrioridades motor;
  nucleo::Tocador tocador(motor);
  REQUIRE(tocador.tocar_lista({"A", "B", "C"}, 0));
  REQUIRE(tocador.tocar_a_seguir("C"));
  motor.caminho_recusado = "C";
  CHECK_FALSE(tocador.proxima());
  CHECK(tocador.estado() == nucleo::Estado::Parado);
  CHECK(tocador.prioridades().caminhos.empty());
  REQUIRE(tocador.proxima()); CHECK(motor.tocadas.back() == "B");
}

TEST_CASE("socket consulta prioridades e recusa remocao com revisao envelhecida") {
  MotorDasPrioridades motor;
  nucleo::Tocador tocador(motor);
  aplicacao::AcoesDeReproducao acoes(tocador);
  api::Arredores arredores{nullptr, nullptr, &acoes};
  REQUIRE(acoes.tocar_lista({"A", "B", "C"}, 0));
  CHECK(api::responde(tocador, arredores, R"({"verbo":"tocar_a_seguir","caminho":"C"})").find("true") != std::string::npos);
  const auto estado = tocador.prioridades();
  const auto resposta = api::responde(tocador, arredores, R"({"verbo":"fila_prioritaria"})");
  CHECK(resposta.find("\"caminhos\":[\"C\"]") != std::string::npos);
  REQUIRE(acoes.proxima());
  const auto remove_antigo = "{\"verbo\":\"retirar_da_prioridade\",\"indice\":0,\"revisao\":" + std::to_string(estado.revisao) + "}";
  CHECK(api::responde(tocador, arredores, remove_antigo).find("recusado") != std::string::npos);
  for (const auto& mensagem : {
      R"({"verbo":"retirar_da_prioridade","indice":0,"revisao":-1})",
      R"({"verbo":"retirar_da_prioridade","indice":0.5,"revisao":1})",
      R"({"verbo":"limpar_prioridades","revisao":1.5})",
      R"({"verbo":"tocar_a_seguir","caminho":""})"})
    CHECK(api::responde(tocador, arredores, mensagem).find("argumento_invalido") != std::string::npos);
}

TEST_CASE("painel de prioridades segue caminho eleito e preserva revisao pintada") {
  tui::PainelDasPrioridades painel;
  tui::atualiza_prioridades(painel, {{"A", "B", "C"}, 1, false});
  CHECK(tui::tecla_nas_prioridades(painel, ftxui::Event::ArrowDown) == tui::PedidoDasPrioridades::Nada);
  CHECK(painel.indice_do_pedido == 1);
  tui::atualiza_prioridades(painel, {{"B", "C"}, 2, true});
  CHECK(painel.indice_do_pedido == 0);
  CHECK(painel.retracto.revisao == 2);
  CHECK(tui::tecla_nas_prioridades(painel, ftxui::Event::Delete) == tui::PedidoDasPrioridades::Retirar);
  tui::atualiza_prioridades(painel, {{}, 3, true});
  CHECK(tui::tecla_nas_prioridades(painel, ftxui::Event::Delete) == tui::PedidoDasPrioridades::Nada);
  CHECK(tui::tecla_nas_prioridades(painel, ftxui::Event::Character('C')) == tui::PedidoDasPrioridades::Limpar);
  CHECK(tui::tecla_nas_prioridades(painel, ftxui::Event::Escape) == tui::PedidoDasPrioridades::Fechar);
  CHECK(tui::ordem_da_tecla(ftxui::Event::Character('u'), {}).verbo == tui::Verbo::TocarASeguir);
  CHECK(tui::ordem_da_tecla(ftxui::Event::Character('U'), {}).verbo == tui::Verbo::AbrePrioridades);
  CHECK(tui::ordem_da_tecla(ftxui::Event::Character('u'), {}, true).verbo == tui::Verbo::Nada);
}


TEST_CASE("pedido de prioridade em fila vazia espera avanço sem começar som sozinho") {
  MotorDasPrioridades motor;
  nucleo::Tocador tocador(motor);
  CHECK_FALSE(tocador.tocar_a_seguir(""));
  REQUIRE(tocador.tocar_a_seguir("primeira"));
  CHECK(motor.tocadas.empty());
  REQUIRE(tocador.prioridades().caminhos.size() == 1);
  REQUIRE(tocador.proxima());
  CHECK(motor.tocadas.back() == "primeira");
  CHECK(tocador.prioridades().caminhos.empty());
}

TEST_CASE("socket retira e limpa prioridades sem alterar a faixa corrente") {
  MotorDasPrioridades motor;
  nucleo::Tocador tocador(motor);
  REQUIRE(tocador.tocar_lista({"A", "B", "C"}, 0));
  REQUIRE(tocador.tocar_a_seguir("C"));
  REQUIRE(tocador.tocar_a_seguir("B"));
  auto revisao = tocador.prioridades().revisao;
  auto mensagem = "{\"verbo\":\"retirar_da_prioridade\",\"indice\":0,\"revisao\":" + std::to_string(revisao) + "}";
  CHECK(api::responde(tocador, mensagem).find("true") != std::string::npos);
  REQUIRE(tocador.prioridades().caminhos.size() == 1);
  CHECK(tocador.prioridades().caminhos.front() == "B");
  revisao = tocador.prioridades().revisao;
  mensagem = "{\"verbo\":\"limpar_prioridades\",\"revisao\":" + std::to_string(revisao) + "}";
  CHECK(api::responde(tocador, mensagem).find("true") != std::string::npos);
  CHECK(tocador.prioridades().caminhos.empty());
  REQUIRE(motor.tocadas.size() == 1);
  CHECK(motor.tocadas.front() == "A");
}

TEST_CASE("painel de prioridades rola para manter o ultimo pedido eleito visivel") {
  tui::PainelDasPrioridades painel;
  nucleo::RetractoDasPrioridades retracto;
  for (int indice_do_pedido = 1; indice_do_pedido <= 20; ++indice_do_pedido)
    retracto.caminhos.push_back("/acervo/faixa-" + std::to_string(indice_do_pedido) + ".flac");
  tui::atualiza_prioridades(painel, std::move(retracto));
  painel.indice_do_pedido = 19;
  auto tela = ftxui::Screen::Create(ftxui::Dimension::Fixed(80), ftxui::Dimension::Fixed(12));
  ftxui::Render(tela, tui::painel_de_prioridades(painel, 80, 12));
  const auto texto_da_tela = tela.ToString();
  CHECK(texto_da_tela.find("faixa-20.flac") != std::string::npos);
  CHECK(texto_da_tela.find("faixa-1.flac") == std::string::npos);
  CHECK(texto_da_tela.find("Delete") != std::string::npos);
}
