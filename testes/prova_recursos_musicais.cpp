// TRACTADO DAS PROVAS DOS RECURSOS MUSICAES.
// Desenho em memoria, motor de mentira e banco em pasta temporaria. Os testes
// medem mudança observavel: pixels, curva recebida, retorno de erro, eleição
// estável e dados relidos depois de fechar o banco. Não abrem som nem rede.
#include <doctest/doctest.h>
#include "tui/visualizacoes.hpp"
#include "tui/paleta_do_espectro.hpp"
#include "tui/recursos.hpp"
#include "tui/catalogo_de_comandos.hpp"
#include "tui/commando.hpp"
#include "nucleo/gostos.hpp"
#include "nucleo/equalizador.hpp"
#include "aplicacao/acoes_de_reproducao.hpp"
#include <ftxui/dom/node.hpp>
#include <ftxui/screen/screen.hpp>
#include <limits>
#include <atomic>
#include <thread>
#include <unistd.h>

namespace {
using namespace mysong;
struct PastaDosGostos {
  std::filesystem::path caminho;
  PastaDosGostos() {
    char molde[] = "/tmp/mysong-gostos-XXXXXX";
    const char* criado = ::mkdtemp(molde);
    if (criado) caminho = criado;
  }
  ~PastaDosGostos() { std::error_code erro; if (!caminho.empty()) std::filesystem::remove_all(caminho, erro); }
};
std::size_t pintadas(const tui::Quadro& quadro) {
  std::size_t quantidade = 0;
  for (const auto& celula : quadro.celulas) if (celula.pinta) ++quantidade;
  return quantidade;
}
class MotorDoEqualizador final : public nucleo::Motor {
 public:
  nucleo::GanhosDoEqualizador ganhos_recebidos{};
  bool aceita = true;
  bool equalizar(const nucleo::GanhosDoEqualizador& ganhos) override {
    if (!aceita) return false;
    ganhos_recebidos = ganhos; return true;
  }
  bool tocar(const std::string&) override { return true; }
  bool pausar() override { return true; }
  bool retomar() override { return true; }
  bool buscar(double) override { return true; }
  bool volume(int) override { return true; }
  double posicao() const override { return 0; }
  double duracao() const override { return 0; }
  nucleo::Estado estado() const override { return nucleo::Estado::Parado; }
  void bombear() override {}
};
nucleo::Faixa canção(const std::string& caminho) {
  nucleo::Faixa faixa;
  faixa.caminho = caminho; faixa.titulo = "Canção \"rara\""; faixa.artista = "Artista"; faixa.album = "Álbum";
  return faixa;
}
}

TEST_CASE("registro visual resolve chaves e barras conservam o desenho anterior") {
  CHECK(tui::visualizacoes().size() == 4);
  CHECK_FALSE(tui::modo_visual_de("desconhecido"));
  for (const auto& descricao : tui::visualizacoes()) {
    REQUIRE(tui::modo_visual_de(descricao.chave));
    CHECK(*tui::modo_visual_de(descricao.chave) == descricao.modo);
  }
  const auto original = tui::compor({.2f,.6f,1.f}, 20, 8);
  const auto barras = tui::compor_visualizacao(tui::ModoVisual::Barras, {.2f,.6f,1.f}, 20, 8);
  REQUIRE(original.celulas.size() == barras.celulas.size());
  for (std::size_t indice_da_celula = 0; indice_da_celula < original.celulas.size(); ++indice_da_celula) {
    CHECK(original.celulas[indice_da_celula].glifo == barras.celulas[indice_da_celula].glifo);
    CHECK(original.celulas[indice_da_celula].pinta == barras.celulas[indice_da_celula].pinta);
  }
}

TEST_CASE("espelho é simetrico e pontos usam no maximo uma celula por coluna") {
  const auto espelho = tui::compor_visualizacao(tui::ModoVisual::Espelho, {.3f,.8f,1.f}, 18, 9);
  for (std::size_t linha = 0; linha < espelho.altura; ++linha)
    for (std::size_t coluna = 0; coluna < espelho.largura; ++coluna) {
      CHECK(espelho.em(linha,coluna).pinta == espelho.em(espelho.altura-1-linha,coluna).pinta);
      CHECK(espelho.em(linha,coluna).glifo == espelho.em(espelho.altura-1-linha,coluna).glifo);
    }
  const auto pontos = tui::compor_visualizacao(tui::ModoVisual::Pontos, {1.f,.8f,1.f}, 18, 9);
  CHECK(pintadas(pontos) > 0);
  for (std::size_t coluna = 0; coluna < pontos.largura; ++coluna) {
    std::size_t quantidade = 0;
    for (std::size_t linha = 0; linha < pontos.altura; ++linha) if (pontos.em(linha,coluna).pinta) ++quantidade;
    CHECK(quantidade <= 1);
  }
}

TEST_CASE("modos visuaes tratam silêncio mudo dimensoes vazias e magnitudes invalidas") {
  for (const auto& descricao : tui::visualizacoes()) {
    CHECK(tui::compor_visualizacao(descricao.modo, {1}, 0, 0).celulas.empty());
    const auto apagado = tui::compor_visualizacao(descricao.modo, {1}, 16, 8, true);
    for (const auto& celula : apagado.celulas)
      if (celula.pinta) CHECK(tui::mesma_tinta(celula.tinta, tui::tokens::rgb(tui::paleta_do_espectro().silencio)));
    const auto quadro = tui::compor_visualizacao(descricao.modo,
        {std::numeric_limits<float>::quiet_NaN(), -1, std::numeric_limits<float>::infinity()}, 1, 1);
    CHECK(quadro.celulas.size() == 1);
  }
  CHECK(pintadas(tui::compor_visualizacao(tui::ModoVisual::Pulso, {0}, 16, 8)) == 0);
  CHECK(pintadas(tui::compor_visualizacao(tui::ModoVisual::Pulso, {1}, 16, 8)) > 0);
}

TEST_CASE("equalizador valida dez ganhos e rejeita preferencia incompleta sem alterar saida") {
  nucleo::GanhosDoEqualizador ganhos{};
  REQUIRE(nucleo::le_ganhos("1 2 3 4 5 6 7 8 9 10", &ganhos));
  const auto anterior = ganhos;
  CHECK_FALSE(nucleo::le_ganhos("1 2 3", &ganhos));
  CHECK_FALSE(nucleo::le_ganhos("1 2 3 4 5 6 7 8 9 13", &ganhos));
  CHECK_FALSE(nucleo::le_ganhos("1 2 3 4 5 6 7 8 9 10 lixo", &ganhos));
  CHECK(ganhos == anterior);
  CHECK(nucleo::guarda_ganhos(ganhos) == "1 2 3 4 5 6 7 8 9 10");
}

TEST_CASE("curvas do equalizador geram filtros numericos com folga e limitador") {
  for (const auto& curva : nucleo::curvas_do_equalizador()) {
    CHECK(nucleo::ganhos_validos(curva.ganhos));
    const auto grafo = nucleo::grafo_do_equalizador(curva.ganhos);
    CHECK(grafo.find("volume=") == 0);
    CHECK(grafo.find("alimiter=limit=0.95:level=false") != std::string::npos);
  }
  auto ganhos = nucleo::curvas_do_equalizador().back().ganhos;
  ganhos[0] = 99;
  CHECK(nucleo::grafo_do_equalizador(ganhos).empty());
}

TEST_CASE("acoes so publicam curva que o motor aceitou e conservam a anterior na recusa") {
  MotorDoEqualizador motor;
  nucleo::Tocador tocador(motor);
  aplicacao::AcoesDeReproducao acoes(tocador);
  const auto rock = nucleo::curvas_do_equalizador()[1].ganhos;
  REQUIRE(acoes.equalizar(rock));
  CHECK(tocador.equalizacao() == rock);
  CHECK(motor.ganhos_recebidos == rock);
  motor.aceita = false;
  CHECK_FALSE(acoes.equalizar({}));
  CHECK(tocador.equalizacao() == rock);
  auto invalida = rock; invalida[5] = -13;
  CHECK_FALSE(acoes.equalizar(invalida));
  CHECK(tocador.equalizacao() == rock);
}

TEST_CASE("favoritas e preferencias sobrevivem a fechar o banco sem depender do indice") {
  PastaDosGostos pasta;
  REQUIRE_FALSE(pasta.caminho.empty());
  const auto arquivo = pasta.caminho / "gostos.sqlite3";
  const auto faixa = canção("/acervo/';DROP TABLE favoritas;--.flac");
  {
    nucleo::GostosDoUsuario gostos(arquivo);
    CHECK(gostos.erro().empty());
    const auto marcada = gostos.alterna_favorita(faixa);
    REQUIRE(marcada.has_value()); CHECK(*marcada);
    REQUIRE(gostos.guarda_preferencia("visualizacao", "espelho"));
    REQUIRE(gostos.guarda_preferencia("equalizador", "1 0 0 0 0 0 0 0 0 0"));
  }
  nucleo::GostosDoUsuario relido(arquivo);
  REQUIRE(relido.favoritas().size() == 1);
  CHECK(relido.favoritas().front().caminho == faixa.caminho);
  CHECK(relido.favoritas().front().titulo == faixa.titulo);
  CHECK(relido.preferencia("visualizacao") == "espelho");
  CHECK(relido.preferencia("equalizador") == "1 0 0 0 0 0 0 0 0 0");
  CHECK(relido.preferencia("inexistente", "padrao") == "padrao");
}

TEST_CASE("desmarcar favorita é idempotente e renomear conserva a identidade guardada") {
  PastaDosGostos pasta; REQUIRE_FALSE(pasta.caminho.empty());
  nucleo::GostosDoUsuario gostos(pasta.caminho / "gostos.sqlite3");
  auto faixa = canção("/acervo/antiga.flac");
  REQUIRE(gostos.marca_favorita(faixa, true));
  auto nova = faixa; nova.caminho = "/acervo/nova.flac"; nova.titulo = "Nome novo";
  REQUIRE(gostos.muda_caminho(faixa.caminho, nova));
  REQUIRE(gostos.favoritas().size() == 1);
  CHECK(gostos.favoritas().front().caminho == nova.caminho);
  CHECK(gostos.favoritas().front().titulo == "Nome novo");
  REQUIRE(gostos.marca_favorita(nova, false));
  REQUIRE(gostos.marca_favorita(nova, false));
  CHECK(gostos.favoritas().empty());
}

TEST_CASE("alternar favoritas em duas conexoes não perde alteracoes concorrentes") {
  PastaDosGostos pasta; REQUIRE_FALSE(pasta.caminho.empty());
  const auto arquivo = pasta.caminho / "gostos.sqlite3";
  nucleo::GostosDoUsuario primeiro(arquivo), segundo(arquivo);
  const auto faixa = canção("/acervo/faixa.flac");
  std::atomic<int> falhas{0};
  auto alterna = [&](nucleo::GostosDoUsuario& gostos) {
    for (int indice_da_alteracao = 0; indice_da_alteracao < 21; ++indice_da_alteracao)
      if (!gostos.alterna_favorita(faixa)) ++falhas;
  };
  std::thread fio_primeiro([&] { alterna(primeiro); });
  std::thread fio_segundo([&] { alterna(segundo); });
  fio_primeiro.join(); fio_segundo.join();
  CHECK(falhas.load() == 0);
  CHECK(primeiro.favoritas().empty());  // quarenta e duas alternâncias
}

TEST_CASE("banco indisponivel informa falha em vez de fingir favorita gravada") {
  PastaDosGostos pasta; REQUIRE_FALSE(pasta.caminho.empty());
  nucleo::GostosDoUsuario gostos(pasta.caminho);  // directorio não é banco
  CHECK_FALSE(gostos.erro().empty());
  CHECK_FALSE(gostos.alterna_favorita(canção("/a")));
  CHECK_FALSE(gostos.guarda_preferencia("visualizacao", "pontos"));
}

TEST_CASE("filtro de recursos ignora caixa e acentos e apaga caracter UTF8 inteiro") {
  tui::PainelDeRecursos painel;
  tui::abre_recursos(painel, tui::TipoDeRecurso::Comandos, "COMANDOS",
      {{"eq", "Equalização da música", "Áudio"}, {"fav", "Favoritas", "Coleção"}}, "");
  for (const char letra : std::string("equalizacao"))
    tui::tecla_nos_recursos(painel, ftxui::Event::Character(letra));
  REQUIRE(painel.visiveis.size() == 1);
  CHECK(tui::recurso_eleito(painel)->identidade == "eq");
  tui::tecla_nos_recursos(painel, ftxui::Event::CtrlU);
  tui::tecla_nos_recursos(painel, ftxui::Event::Character("ç"));
  tui::tecla_nos_recursos(painel, ftxui::Event::Backspace);
  CHECK(painel.filtro.empty());
  CHECK(painel.visiveis.size() == 2);
}

TEST_CASE("painel preserva identidade ao renovar linhas e não executa item indisponivel") {
  tui::PainelDeRecursos painel;
  tui::abre_recursos(painel, tui::TipoDeRecurso::Favoritas, "FAVORITAS",
      {{"a", "A", ""}, {"b", "B", "", false}}, "");
  tui::tecla_nos_recursos(painel, ftxui::Event::ArrowDown);
  CHECK(tui::tecla_nos_recursos(painel, ftxui::Event::Return) == tui::PedidoDeRecurso::Nada);
  tui::substitui_entradas(painel, {{"b", "B", "", false}});
  CHECK(painel.indice_eleito == 0);
  CHECK(tui::recurso_eleito(painel)->identidade == "b");
  CHECK(tui::tecla_nos_recursos(painel, ftxui::Event::Delete) == tui::PedidoDeRecurso::Retirar);
  CHECK(tui::tecla_nos_recursos(painel, ftxui::Event::Escape) == tui::PedidoDeRecurso::Fechar);
}

TEST_CASE("ajuda e paleta partilham descricoes e atalhos executaveis respeitam contexto") {
  const auto grupos = tui::taboada_da_ajuda();
  const auto& comandos = tui::catalogo_de_comandos();
  std::size_t quantidade_da_ajuda = 0;
  for (const auto& grupo : grupos) quantidade_da_ajuda += grupo.linhas.size();
  CHECK(quantidade_da_ajuda == comandos.size());
  bool achou_equalizador = false, achou_favorita = false;
  for (const auto& comando : comandos) {
    if (comando.atalho == "F5") { REQUIRE(comando.tecla); CHECK(*comando.tecla == ftxui::Event::F5); achou_equalizador = true; }
    if (comando.atalho == "*") {
      CHECK_FALSE(tui::comando_disponivel(comando, {}));
      CHECK(tui::comando_disponivel(comando, {true,false,false,false}));
      achou_favorita = true;
    }
  }
  CHECK(achou_equalizador); CHECK(achou_favorita);
  CHECK(tui::ordem_da_tecla(ftxui::Event::F4, {}).verbo == tui::Verbo::AbreVisualizacoes);
  CHECK(tui::ordem_da_tecla(ftxui::Event::F5, {}).verbo == tui::Verbo::AbreEqualizador);
  CHECK(tui::ordem_da_tecla(ftxui::Event::F12, {}).verbo == tui::Verbo::AbreFavoritas);
  CHECK(tui::ordem_da_tecla(ftxui::Event::CtrlK, {}).verbo == tui::Verbo::AbrePaleta);
  CHECK(tui::ordem_da_tecla(ftxui::Event::CtrlK, {}, true).verbo == tui::Verbo::Nada);
}

TEST_CASE("painel rola até a escolha e mostra filtro aviso e rodape") {
  tui::PainelDeRecursos painel;
  std::vector<tui::EntradaDeRecurso> entradas;
  for (int indice_da_entrada = 0; indice_da_entrada < 20; ++indice_da_entrada)
    entradas.push_back({std::to_string(indice_da_entrada), "Escolha " + std::to_string(indice_da_entrada), "detalhe"});
  tui::abre_recursos(painel, tui::TipoDeRecurso::Visualizacoes, "VISUALIZAÇÕES", std::move(entradas), "Enter aplica");
  painel.indice_eleito = 19;
  auto tela = ftxui::Screen::Create(ftxui::Dimension::Fixed(80), ftxui::Dimension::Fixed(15));
  ftxui::Render(tela, tui::elemento_dos_recursos(painel,80,15));
  CHECK(tela.ToString().find("Escolha 19") != std::string::npos);
  CHECK(tela.ToString().find("Escolha 0 ·") == std::string::npos);
  CHECK(tela.ToString().find("Enter aplica") != std::string::npos);
}
