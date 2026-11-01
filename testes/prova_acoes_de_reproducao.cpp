#include <doctest/doctest.h>
#include "aplicacao/acoes_de_reproducao.hpp"
#include "api/protocolo.hpp"
#include <limits>

namespace {
class MotorDasAcoes final : public mysong::nucleo::Motor {
 public:
  mysong::nucleo::Estado estado_actual = mysong::nucleo::Estado::Parado;
  std::string caminho_tocado;
  double posicao_actual = 0;
  int volume_actual = 100;
  bool tocar(const std::string& caminho) override {
    caminho_tocado = caminho;
    estado_actual = mysong::nucleo::Estado::Tocando;
    return true;
  }
  bool pausar() override { estado_actual = mysong::nucleo::Estado::Pausado; return true; }
  bool retomar() override { estado_actual = mysong::nucleo::Estado::Tocando; return true; }
  bool buscar(double segundos) override { posicao_actual = segundos; return true; }
  bool volume(int porcento) override { volume_actual = porcento; return true; }
  double posicao() const override { return posicao_actual; }
  double duracao() const override { return 100; }
  mysong::nucleo::Estado estado() const override { return estado_actual; }
  void bombear() override {}
};
struct VideoDasAcoes {
  bool rodando = true, pausado = false;
  double posicao = -1, deslocamento = 0;
  int volume = -1;
  mysong::aplicacao::ControlesDoVideo controles() {
    return {
      [this] { return rodando; }, [this] { return pausado; },
      [this] { pausado = true; return true; }, [this] { pausado = false; return true; },
      [this](double segundos) { posicao = segundos; return true; },
      [this](double segundos) { deslocamento = segundos; return true; },
      [this](int porcento) { volume = porcento; return true; }};
  }
};
}

TEST_CASE("acoes da fila conservam navegacao modos volume e recusa nas bordas") {
  using namespace mysong;
  MotorDasAcoes motor;
  nucleo::Tocador tocador(motor);
  aplicacao::AcoesDeReproducao acoes(tocador);
  CHECK_FALSE(acoes.tocar_corrente());
  REQUIRE(acoes.tocar_lista({"primeira", "segunda"}, 0));
  CHECK(motor.caminho_tocado == "primeira");
  CHECK(acoes.proxima());
  CHECK(motor.caminho_tocado == "segunda");
  REQUIRE(acoes.proxima());
  CHECK(motor.caminho_tocado == "primeira");
  REQUIRE(acoes.anterior());
  CHECK(motor.caminho_tocado == "segunda");
  CHECK(acoes.ir_para(1));
  CHECK_FALSE(acoes.ir_para(99));
  CHECK(acoes.pausar());
  CHECK(motor.estado_actual == nucleo::Estado::Pausado);
  CHECK(acoes.alternar_pausa());
  CHECK(motor.estado_actual == nucleo::Estado::Tocando);
  CHECK(acoes.volume(150));
  CHECK(motor.volume_actual == 100);
  acoes.embaralhar(true);
  CHECK(tocador.retracto().embaralhado);
  acoes.repetir(nucleo::Repeticao::Uma);
  CHECK(tocador.retracto().repeticao == nucleo::Repeticao::Uma);
  CHECK(acoes.buscar(-10));
  CHECK(motor.posicao_actual == 0);
  CHECK(acoes.buscar(10, true));
  CHECK(motor.posicao_actual == 10);
  CHECK_FALSE(acoes.buscar(std::numeric_limits<double>::infinity()));
}

TEST_CASE("acoes encaminham pausa busca e volume ao video e voltam ao audio ao fechar") {
  using namespace mysong;
  MotorDasAcoes motor;
  nucleo::Tocador tocador(motor);
  REQUIRE(tocador.tocar_lista({"audio"}, 0));
  VideoDasAcoes video;
  aplicacao::AcoesDeReproducao acoes(tocador, video.controles());
  CHECK(acoes.pausar());
  CHECK(video.pausado);
  CHECK(motor.estado_actual == nucleo::Estado::Tocando);
  CHECK(acoes.alternar_pausa());
  CHECK_FALSE(video.pausado);
  CHECK(acoes.buscar(12));
  CHECK(video.posicao == 12);
  CHECK(acoes.buscar(-5, true));
  CHECK(video.deslocamento == -5);
  CHECK(acoes.volume(150));
  CHECK(video.volume == 100);
  CHECK(acoes.alterna_mudo());
  CHECK(motor.volume_actual == 0);
  CHECK(video.volume == 100);
  video.rodando = false;
  CHECK(acoes.pausar());
  CHECK(motor.estado_actual == nucleo::Estado::Pausado);
  CHECK(acoes.retomar());
  CHECK(motor.estado_actual == nucleo::Estado::Tocando);
}

TEST_CASE("socket usa a mesma casa de acoes e controla video como a interface") {
  using namespace mysong;
  MotorDasAcoes motor;
  nucleo::Tocador tocador(motor);
  REQUIRE(tocador.tocar_lista({"audio"}, 0));
  VideoDasAcoes video;
  aplicacao::AcoesDeReproducao acoes(tocador, video.controles());
  api::Arredores arredores{nullptr, nullptr, &acoes};
  CHECK(api::responde(tocador, arredores, R"({"verbo":"pausar"})").find("true") != std::string::npos);
  CHECK(video.pausado);
  CHECK(motor.estado_actual == nucleo::Estado::Tocando);
  api::responde(tocador, arredores, R"({"verbo":"retomar"})");
  CHECK_FALSE(video.pausado);
  api::responde(tocador, arredores, R"({"verbo":"buscar","segundos":22})");
  CHECK(video.posicao == 22);
  api::responde(tocador, arredores, R"({"verbo":"volume","porcento":37})");
  CHECK(video.volume == 37);
}
