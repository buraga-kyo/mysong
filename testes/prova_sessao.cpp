// TRACTADO DA PROVA DA RETOMADA.
// O motor de mentira registra a ordem das chamadas. Assim «restaurar pausado»
// precisa provar ausencia de carga, não apenas um rótulo Pausado na tela.
// Disco só em pasta temporaria; arquivo do operador algum entra nesta prova.
#include <doctest/doctest.h>
#include "aplicacao/sessao.hpp"
#include "nucleo/ajustes.hpp"
#include <cmath>
#include <fstream>
#include <limits>
#include <unistd.h>

namespace {
using namespace mysong;
struct PastaDaSessao {
  std::filesystem::path caminho;
  PastaDaSessao() {
    char molde[] = "/tmp/mysong-sessao-XXXXXX";
    const auto* criado = ::mkdtemp(molde);
    if (criado) caminho = criado;
  }
  ~PastaDaSessao() {
    std::error_code erro;
    if (!caminho.empty()) std::filesystem::remove_all(caminho, erro);
  }
  std::filesystem::path faixa(const std::string& nome) const {
    const auto arquivo = caminho / nome;
    std::ofstream(arquivo).put('x');
    return arquivo;
  }
};
std::string le_texto(const std::filesystem::path& caminho) {
  std::ifstream arquivo(caminho);
  return {std::istreambuf_iterator<char>(arquivo), std::istreambuf_iterator<char>()};
}
nucleo::EstadoDaSessao sessao_de_exemplo() {
  nucleo::EstadoDaSessao estado;
  estado.fila.faixas = {"/acervo/A.flac", "/acervo/B.flac", "/acervo/C.flac", "/acervo/D.flac"};
  estado.fila.indice = 3;
  estado.fila.embaralhado = true;
  estado.fila.repeticao = nucleo::Repeticao::Todas;
  estado.fila.ordem = {0, 2, 1, 3};
  estado.fila.prioridades = {1};
  estado.fila.origem = 0;
  estado.posicao = 42.125;
  estado.duracao = 180;
  return estado;
}
class MotorDaSessao final : public nucleo::Motor {
 public:
  nucleo::Estado estado_actual = nucleo::Estado::Parado;
  std::vector<std::string> chamadas;
  double posicao_actual = 0;
  int volume_actual = 100;
  bool recusa_carga = false, recusa_busca = false;
  bool tocar(const std::string& caminho) override {
    chamadas.push_back("tocar:" + caminho);
    if (recusa_carga) return false;
    estado_actual = nucleo::Estado::Tocando;
    posicao_actual = 0;
    return true;
  }
  bool pausar() override { chamadas.push_back("pausar"); estado_actual = nucleo::Estado::Pausado; return true; }
  bool retomar() override { chamadas.push_back("retomar"); estado_actual = nucleo::Estado::Tocando; return true; }
  bool buscar(double segundos) override {
    chamadas.push_back("buscar");
    if (recusa_busca) return false;
    posicao_actual = segundos;
    return true;
  }
  bool volume(int porcento) override {
    volume_actual = porcento;
    chamadas.push_back("volume:" + std::to_string(porcento));
    return true;
  }
  double posicao() const override { return posicao_actual; }
  double duracao() const override { return 100; }
  nucleo::Estado estado() const override { return estado_actual; }
  void bombear() override { chamadas.push_back("bombear"); }
};
}

TEST_CASE("sessao conserva permutacao prioridade corrente pendentes e origem sem novo sorteio") {
  const auto estado = sessao_de_exemplo();
  nucleo::Fila fila;
  REQUIRE(fila.restaura(estado.fila));
  CHECK(fila.corrente() == "/acervo/D.flac");
  CHECK(fila.ordem() == estado.fila.ordem);
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "/acervo/B.flac");
  REQUIRE(fila.proxima()); CHECK(fila.corrente() == "/acervo/C.flac");
  CHECK(fila.ordem() == estado.fila.ordem);
}

TEST_CASE("estado invalido não altera fila existente nem aceita assentos repetidos") {
  nucleo::Fila fila;
  fila.junta("preservada");
  auto estado = sessao_de_exemplo();
  estado.fila.ordem = {0, 1, 1, 3};
  CHECK_FALSE(fila.restaura(estado.fila));
  CHECK(fila.corrente() == "preservada");
  estado = sessao_de_exemplo(); estado.fila.prioridades = {1, 1};
  CHECK_FALSE(fila.restaura(estado.fila));
  estado = sessao_de_exemplo(); estado.fila.origem = 99;
  CHECK_FALSE(fila.restaura(estado.fila));
  estado = sessao_de_exemplo(); estado.fila.indice = 99;
  CHECK_FALSE(fila.restaura(estado.fila));
  CHECK(fila.tamanho() == 1);
}

TEST_CASE("restaurar sessão não carrega motor e posição sobrevive ás batidas pausadas") {
  MotorDaSessao motor;
  nucleo::Tocador tocador(motor);
  const auto estado = sessao_de_exemplo();
  REQUIRE(tocador.restaura_sessao(estado));
  for (int indice_da_batida = 0; indice_da_batida < 5; ++indice_da_batida) tocador.pulsa();
  CHECK(motor.chamadas.empty());
  CHECK(tocador.estado() == nucleo::Estado::Pausado);
  CHECK(tocador.posicao() == doctest::Approx(42.125));
  CHECK(tocador.duracao() == 180);
  CHECK(tocador.retracto().posicao == doctest::Approx(42.125));
  CHECK(tocador.sessao().fila.origem == estado.fila.origem);
  CHECK(tocador.sessao().fila.ordem == estado.fila.ordem);
  REQUIRE(tocador.retomar());
  REQUIRE(motor.chamadas.size() == 4);
  CHECK(motor.chamadas[0] == "volume:0");
  CHECK(motor.chamadas[1] == "tocar:/acervo/D.flac");
  CHECK(motor.chamadas[2] == "buscar");
  CHECK(motor.chamadas[3] == "volume:100");
  CHECK(motor.posicao_actual == doctest::Approx(42.125));
  CHECK(tocador.estado() == nucleo::Estado::Tocando);
  REQUIRE(tocador.proxima()); CHECK(*tocador.retracto().faixa == "/acervo/B.flac");
  REQUIRE(tocador.proxima()); CHECK(*tocador.retracto().faixa == "/acervo/C.flac");
}

TEST_CASE("buscar antes de retomar só altera posição preparada e não abre som") {
  MotorDaSessao motor;
  nucleo::Tocador tocador(motor);
  REQUIRE(tocador.restaura_sessao(sessao_de_exemplo()));
  REQUIRE(tocador.buscar(65));
  CHECK(motor.chamadas.empty());
  REQUIRE(tocador.retomar());
  CHECK(motor.posicao_actual == 65);
}

TEST_CASE("falha ao retomar conserva posição e permite tentar de novo") {
  MotorDaSessao motor;
  nucleo::Tocador tocador(motor);
  REQUIRE(tocador.restaura_sessao(sessao_de_exemplo()));
  motor.recusa_carga = true;
  CHECK_FALSE(tocador.retomar());
  CHECK(tocador.posicao() == doctest::Approx(42.125));
  motor.recusa_carga = false;
  motor.recusa_busca = true;
  CHECK_FALSE(tocador.retomar());
  CHECK(motor.volume_actual == 0);
  CHECK(motor.estado_actual == nucleo::Estado::Pausado);
  CHECK(tocador.sessao().posicao == doctest::Approx(42.125));
  motor.recusa_busca = false;
  REQUIRE(tocador.retomar());
  CHECK(motor.posicao_actual == doctest::Approx(42.125));
  CHECK(motor.volume_actual == 100);
}

TEST_CASE("sessao não substitue tocador que já tem reprodução e avanço não herda posição antiga") {
  MotorDaSessao motor;
  nucleo::Tocador tocador(motor);
  REQUIRE(tocador.tocar("nova"));
  CHECK_FALSE(tocador.restaura_sessao(sessao_de_exemplo()));
  CHECK(*tocador.retracto().faixa == "nova");
  MotorDaSessao outro_motor;
  nucleo::Tocador outro_tocador(outro_motor);
  REQUIRE(outro_tocador.restaura_sessao(sessao_de_exemplo()));
  REQUIRE(outro_tocador.proxima());
  CHECK(outro_motor.posicao_actual == 0);
  CHECK(*outro_tocador.retracto().faixa == "/acervo/B.flac");
}

TEST_CASE("JSON da sessão conserva acentos aspas quebras e precisão da posição") {
  auto estado = sessao_de_exemplo();
  estado.fila.faixas[1] = "/acervo/Canção \"rara\"\\ao vivo\n.flac";
  std::string razao;
  const auto recuperado = aplicacao::interpreta_sessao(aplicacao::escreve_sessao(estado), &razao);
  REQUIRE(recuperado.has_value());
  CHECK(razao.empty());
  CHECK(recuperado->fila.faixas == estado.fila.faixas);
  CHECK(recuperado->fila.ordem == estado.fila.ordem);
  CHECK(recuperado->fila.prioridades == estado.fila.prioridades);
  CHECK(recuperado->fila.origem == estado.fila.origem);
  CHECK(recuperado->posicao == estado.posicao);
}

TEST_CASE("sessao rejeita arquivo truncado versão desconhecida valores enormes e percurso corrompido") {
  std::string razao;
  CHECK_FALSE(aplicacao::interpreta_sessao("{", &razao)); CHECK_FALSE(razao.empty());
  CHECK_FALSE(aplicacao::interpreta_sessao("{\"versao\":99}", &razao));
  auto texto = aplicacao::escreve_sessao(sessao_de_exemplo());
  const auto inicio = texto.find("\"indice\":3");
  REQUIRE(inicio != std::string::npos);
  texto.replace(inicio, std::string("\"indice\":3").size(), "\"indice\":3.5");
  CHECK_FALSE(aplicacao::interpreta_sessao(texto, &razao));
  auto estado = sessao_de_exemplo(); estado.posicao = std::numeric_limits<double>::infinity();
  CHECK(aplicacao::escreve_sessao(estado).empty());
  estado.posicao = 1e100; CHECK(aplicacao::escreve_sessao(estado).empty());
  estado.posicao = -1; CHECK(aplicacao::escreve_sessao(estado).empty());
  CHECK_FALSE(aplicacao::interpreta_sessao(std::string(aplicacao::BYTES_DA_SESSAO_NO_MAXIMO + 1, 'x'), &razao));
}

TEST_CASE("arquivos ausentes remapeiam indices prioridades e permutacao juntos") {
  auto estado = sessao_de_exemplo();
  const auto filtrado = aplicacao::retira_arquivos_ausentes(estado, [](const std::string& caminho) {
    return caminho != "/acervo/B.flac";
  });
  REQUIRE(nucleo::estado_da_sessao_valido(filtrado));
  CHECK(filtrado.fila.faixas == std::vector<std::string>{"/acervo/A.flac", "/acervo/C.flac", "/acervo/D.flac"});
  CHECK(filtrado.fila.indice == 2);
  CHECK(filtrado.fila.ordem == std::vector<std::size_t>{0, 1, 2});
  CHECK(filtrado.fila.prioridades.empty());
  CHECK(filtrado.fila.origem == 0);
  CHECK(filtrado.posicao == estado.posicao);
}

TEST_CASE("prioridade ausente devolve origem pausada sem posição d'outra faixa") {
  auto estado = sessao_de_exemplo();
  const auto filtrado = aplicacao::retira_arquivos_ausentes(estado, [](const std::string& caminho) {
    return caminho != "/acervo/D.flac";
  });
  REQUIRE(nucleo::estado_da_sessao_valido(filtrado));
  CHECK(filtrado.fila.indice == 0);
  CHECK_FALSE(filtrado.fila.origem.has_value());
  CHECK(filtrado.fila.prioridades == std::vector<std::size_t>{1});
  CHECK(filtrado.posicao == 0);
}

TEST_CASE("origem ausente abandona desvio e nenhum arquivo sobrevivente dá sessão vazia valida") {
  auto estado = sessao_de_exemplo();
  const auto filtrado = aplicacao::retira_arquivos_ausentes(estado, [](const std::string& caminho) {
    return caminho != "/acervo/A.flac";
  });
  CHECK(nucleo::estado_da_sessao_valido(filtrado));
  CHECK_FALSE(filtrado.fila.origem.has_value());
  const auto vazio = aplicacao::retira_arquivos_ausentes(estado, [](const std::string&) { return false; });
  CHECK(nucleo::estado_da_sessao_valido(vazio));
  CHECK(vazio.fila.faixas.empty());
}

TEST_CASE("sessao ausente não é erro e gravacao atomica produz arquivo privado legivel") {
  PastaDaSessao pasta;
  REQUIRE_FALSE(pasta.caminho.empty());
  const auto faixa = pasta.faixa("Canção.flac");
  nucleo::EstadoDaSessao estado;
  estado.fila.faixas = {faixa.string()}; estado.posicao = 12.345; estado.duracao = 120;
  const auto arquivo = pasta.caminho / "sessao.json";
  std::string razao;
  CHECK_FALSE(aplicacao::le_sessao(arquivo, &razao)); CHECK(razao.empty());
  REQUIRE(aplicacao::grava_sessao(arquivo, estado, &razao));
  const auto recuperado = aplicacao::le_sessao(arquivo, &razao);
  REQUIRE(recuperado.has_value());
  CHECK(recuperado->posicao == estado.posicao);
  CHECK(recuperado->fila.faixas == estado.fila.faixas);
  const auto permissoes = std::filesystem::status(arquivo).permissions();
  CHECK((permissoes & std::filesystem::perms::group_all) == std::filesystem::perms::none);
  CHECK((permissoes & std::filesystem::perms::others_all) == std::filesystem::perms::none);
  const auto quantidade_de_entradas = std::distance(std::filesystem::directory_iterator(pasta.caminho),
                                                  std::filesystem::directory_iterator{});
  CHECK(quantidade_de_entradas == 2);
}

TEST_CASE("sessao invalida conserva arquivo anterior e falha de rename remove temporario") {
  PastaDaSessao pasta;
  REQUIRE_FALSE(pasta.caminho.empty());
  auto estado = sessao_de_exemplo();
  const auto arquivo = pasta.caminho / "sessao.json";
  std::string razao;
  REQUIRE(aplicacao::grava_sessao(arquivo, estado, &razao));
  const auto anterior = le_texto(arquivo);
  estado.fila.indice = 99;
  CHECK_FALSE(aplicacao::grava_sessao(arquivo, estado, &razao));
  CHECK(le_texto(arquivo) == anterior);
  const auto destino_impossivel = pasta.caminho / "directorio";
  std::filesystem::create_directory(destino_impossivel);
  estado = sessao_de_exemplo();
  CHECK_FALSE(aplicacao::grava_sessao(destino_impossivel, estado, &razao));
  CHECK_FALSE(razao.empty());
  CHECK(std::filesystem::is_directory(destino_impossivel));
  std::size_t quantidade_de_entradas = 0;
  for (const auto& item : std::filesystem::directory_iterator(pasta.caminho)) {
    (void)item;
    ++quantidade_de_entradas;
  }
  CHECK(quantidade_de_entradas == 2);
}

TEST_CASE("argumentos prevalecem sobre sessão corrompida e configuração pode impedir leitura") {
  PastaDaSessao pasta;
  REQUIRE_FALSE(pasta.caminho.empty());
  const auto arquivo = pasta.caminho / "sessao.json";
  std::ofstream(arquivo) << "isto não é JSON";
  MotorDaSessao motor;
  nucleo::Tocador tocador(motor);
  std::string razao;
  REQUIRE(aplicacao::prepara_reproducao(tocador, {"nova.flac"}, arquivo, true, &razao));
  CHECK(razao.empty());
  CHECK(*tocador.retracto().faixa == "nova.flac");
  MotorDaSessao outro_motor;
  nucleo::Tocador outro_tocador(outro_motor);
  REQUIRE(aplicacao::prepara_reproducao(outro_tocador, {}, arquivo, false, &razao));
  CHECK(outro_motor.chamadas.empty());
  CHECK_FALSE(aplicacao::prepara_reproducao(outro_tocador, {}, arquivo, true, &razao));
  CHECK_FALSE(razao.empty());
  CHECK(outro_motor.chamadas.empty());
}

TEST_CASE("abrir sessão gravada integra leitura remapeamento e preparo silencioso") {
  PastaDaSessao pasta;
  REQUIRE_FALSE(pasta.caminho.empty());
  auto estado = sessao_de_exemplo();
  for (std::size_t indice_da_faixa = 0; indice_da_faixa < estado.fila.faixas.size(); ++indice_da_faixa)
    estado.fila.faixas[indice_da_faixa] = pasta.faixa(std::to_string(indice_da_faixa) + ".flac").string();
  const auto arquivo = pasta.caminho / "sessao.json";
  std::string razao;
  REQUIRE(aplicacao::grava_sessao(arquivo, estado, &razao));
  std::filesystem::remove(estado.fila.faixas[1]);
  MotorDaSessao motor;
  nucleo::Tocador tocador(motor);
  REQUIRE(aplicacao::prepara_reproducao(tocador, {}, arquivo, true, &razao));
  CHECK(motor.chamadas.empty());
  CHECK(tocador.estado() == nucleo::Estado::Pausado);
  CHECK(tocador.sessao().fila.origem == 0);
  CHECK(tocador.sessao().fila.prioridades.empty());
  CHECK(tocador.sessao().fila.indice == 2);
  CHECK(tocador.sessao().posicao == estado.posicao);
}

TEST_CASE("configuração de retomada aceita sim e nao e informa valor invalido") {
  for (const auto& palavra : {"sim", "nao", "talvez"}) {
    nucleo::Ajustes ajustes;
    nucleo::Degraus degraus;
    degraus.arquivo = nucleo::ler_pares(std::string("retomar_sessao = ") + palavra, &ajustes);
    nucleo::resolver(degraus, "/acervo", [](const std::string&) { return true; }, &ajustes);
    CHECK(ajustes.retomar_sessao.valor == (std::string(palavra) != "nao"));
    CHECK(ajustes.queixas.empty() == (std::string(palavra) != "talvez"));
  }
}


TEST_CASE("corrente removida escolhe a proxima sobrevivente no percurso salvo") {
  auto estado = sessao_de_exemplo();
  estado.fila.indice = 2;
  estado.fila.origem.reset();
  estado.fila.prioridades.clear();
  const auto filtrado = aplicacao::retira_arquivos_ausentes(estado, [](const std::string& caminho) {
    return caminho != "/acervo/C.flac";
  });
  // Ordem antiga A C B D: depois de C vem B, que agora ocupa o assento um.
  CHECK(filtrado.fila.indice == 1);
  CHECK(filtrado.fila.faixas[filtrado.fila.indice] == "/acervo/B.flac");
  CHECK(filtrado.posicao == 0);
  CHECK(nucleo::estado_da_sessao_valido(filtrado));
}

TEST_CASE("gravar caminho relativo fixa directorio e regravar sem retomar conserva posição") {
  PastaDaSessao pasta;
  REQUIRE_FALSE(pasta.caminho.empty());
  const auto faixa = pasta.faixa("faixa.flac");
  nucleo::EstadoDaSessao estado;
  estado.fila.faixas = {std::filesystem::relative(faixa).string()};
  estado.posicao = 19.5; estado.duracao = 100;
  const auto arquivo = pasta.caminho / "sessao.json";
  std::string razao;
  REQUIRE(aplicacao::grava_sessao(arquivo, estado, &razao));
  MotorDaSessao motor;
  nucleo::Tocador tocador(motor);
  REQUIRE(aplicacao::prepara_reproducao(tocador, {}, arquivo, true, &razao));
  CHECK(motor.chamadas.empty());
  REQUIRE(aplicacao::grava_sessao(arquivo, tocador.sessao(), &razao));
  const auto relido = aplicacao::le_sessao(arquivo, &razao);
  REQUIRE(relido.has_value());
  CHECK(relido->fila.faixas.front() == faixa.string());
  CHECK(relido->posicao == 19.5);
}

TEST_CASE("retomada respeita volume actual e não reintroduz volume d'outra sessão") {
  MotorDaSessao motor;
  nucleo::Tocador tocador(motor);
  REQUIRE(tocador.volume(35));
  REQUIRE(tocador.restaura_sessao(sessao_de_exemplo()));
  REQUIRE(tocador.retomar());
  CHECK(motor.volume_actual == 35);
}
