// ══════════════════════════════════════════════════════════════════════════
//   TRACTADO DA PROVA DA FILA, testes/prova_fila.cpp
// ══════════════════════════════════════════════════════════════════════════
// Prova a fila SEM mpv, sem placa de som e sem arquivo em disco: os caminhos
// que se lhe entregam são cadeias que ella nunca abre. É metade do aceite que
// se pode provar em machina surda, e é por isso que a fila vive em tractado
// apartado do motor.
//
// DOMÍNIO ......... uma Fila armada aqui mesmo, com zero, uma ou tres faixas.
// CONTRA-DOMÍNIO .. veredicto do doctest, e por elle o status do ctest.
// INVARIANTE ...... nenhum caso d'esta prova toca no systema de arquivos nem
//                   na saída de áudio; roda igual em machina sem som algum.
// Q.E.D. .......... a ordem lida de volta é a ordem que o cliente definiu, e
//                   os passos que a issue pede respondem por booleano em vez
//                   de excepção, de sorte que a borda se assere e não se
//                   apanha.
// ══════════════════════════════════════════════════════════════════════════
#include <doctest/doctest.h>

#include <algorithm>

#include "nucleo/fila.hpp"

namespace {

// Tres faixas, na ordem em que o cliente as definiu.
mysong::nucleo::Fila com_tres() {
  mysong::nucleo::Fila fila;
  fila.junta("primeira.wav");
  fila.junta("segunda.wav");
  fila.junta("terceira.wav");
  return fila;
}

// Cinco faixas, que é o numero com que o aceite da issue #62 está escripto.
mysong::nucleo::Fila com_cinco() {
  mysong::nucleo::Fila fila;
  for (const char* nome : {"a.wav", "b.wav", "c.wav", "d.wav", "e.wav"})
    fila.junta(nome);
  return fila;
}

// O passeio inteiro para deante, colhendo o assento por onde se passa. Colhe-se
// o de partida tambem: elle é uma das faixas por que se passou.
std::vector<std::size_t> passeio(mysong::nucleo::Fila& fila) {
  std::vector<std::size_t> visitados{fila.indice()};
  for (std::size_t i = 1; i < fila.tamanho(); ++i) {
    REQUIRE(fila.proxima());
    visitados.push_back(fila.indice());
  }
  return visitados;
}

using Repeticao = mysong::nucleo::Repeticao;

}  // namespace

TEST_CASE("embaralhada, a fila passa por todas as faixas sem repetir nenhuma") {
  auto fila = com_cinco();
  fila.embaralhar(true);
  std::vector<std::size_t> visitados = passeio(fila);
  REQUIRE(visitados.size() == 5);      // cinco passos, e não quatro nem seis
  CHECK(visitados.front() == 0);       // a corrente vae ao principio
  std::sort(visitados.begin(), visitados.end());
  const std::vector<std::size_t> todos = {0, 1, 2, 3, 4};
  CHECK(visitados == todos);           // as cinco, e nenhuma duas vezes
}

TEST_CASE("desligar o embaralhar restitue a ordem e conserva a faixa") {
  auto fila = com_cinco();
  CHECK(fila.ir_para(2));
  fila.embaralhar(true);
  CHECK(fila.corrente() == "c.wav");  // ligar não troca a faixa
  REQUIRE(fila.proxima());
  REQUIRE(fila.proxima());
  const std::string tocando(fila.corrente());
  fila.embaralhar(false);
  CHECK(fila.corrente() == tocando);  // desligar tambem não
  const std::vector<std::string> chegada = {"a.wav", "b.wav", "c.wav", "d.wav",
                                            "e.wav"};
  CHECK(fila.todas() == chegada);
  CHECK(fila.ordem().empty());
}

TEST_CASE("a fila guarda a ordem que o cliente definiu") {
  auto fila = com_tres();
  CHECK_FALSE(fila.vazia());
  CHECK(fila.tamanho() == 3);
  CHECK(fila.indice() == 0);
  CHECK(fila.corrente() == "primeira.wav");
}

TEST_CASE("a fila anda nos dous sentidos e volta ao ponto de partida") {
  auto fila = com_tres();
  CHECK(fila.proxima());
  CHECK(fila.corrente() == "segunda.wav");
  CHECK(fila.proxima());
  CHECK(fila.corrente() == "terceira.wav");
  CHECK(fila.anterior());
  CHECK(fila.anterior());
  CHECK(fila.corrente() == "primeira.wav");
  CHECK(fila.indice() == 0);
}

// ══════════════════════════════════════════════════════════════════════════
//   Da lavra do eminente Doutor BRAGA US., Braga Us ✒
TEST_CASE("fila vazia responde, e não erra") {
  mysong::nucleo::Fila fila;
  CHECK(fila.vazia());
  CHECK(fila.tamanho() == 0);
  CHECK(fila.corrente().empty());
  CHECK_FALSE(fila.proxima());
  CHECK_FALSE(fila.anterior());
  CHECK_FALSE(fila.ir_para(0));
}

TEST_CASE("a fila volta do ultimo ao primeiro mesmo sem repetir") {
  auto fila = com_tres();
  CHECK(fila.ir_para(2));
  REQUIRE(fila.proxima());
  CHECK(fila.indice() == 0);
  CHECK(fila.corrente() == "primeira.wav");
}

TEST_CASE("anterior na primeira faixa volta a ultima") {
  auto fila = com_tres();
  REQUIRE(fila.anterior());
  CHECK(fila.indice() == 2);
  CHECK(fila.corrente() == "terceira.wav");
  CHECK_FALSE(fila.ir_para(3));
  CHECK(fila.indice() == 2);
}

TEST_CASE("esvaziada, a fila torna ao estado de vazia") {
  auto fila = com_tres();
  CHECK(fila.proxima());
  fila.esvazia();
  CHECK(fila.vazia());
  CHECK(fila.indice() == 0);
}

TEST_CASE("todas dá a vista inteira, na ordem que o cliente definiu") {
  auto fila = com_tres();
  const std::vector<std::string> esperado = {"primeira.wav", "segunda.wav",
                                             "terceira.wav"};
  CHECK(fila.todas() == esperado);
  CHECK(mysong::nucleo::Fila().todas().empty());
}

// ══════════════════════════════════════════════════════════════════════════

// A issue #62 diz que a permutação NÃO se re-sorteia ao esgotar: com o repetir
// em «todas», a segunda volta corre a MESMA ordem da primeira. É a differença
// entre embaralhar uma vez e embaralhar a cada volta, e sem este caso ella
// passaria calada, que as duas lavras se parecem em toda a primeira volta.
TEST_CASE("esgotada, a permutação não se re-sorteia") {
  auto fila = com_cinco();
  fila.embaralhar(true);
  fila.repetir(mysong::nucleo::Repeticao::Todas);
  const std::vector<std::size_t> sorteada = fila.ordem();
  REQUIRE(sorteada.size() == 5);
  std::vector<std::size_t> primeira, segunda;
  for (int volta = 0; volta < 5; ++volta) {
    primeira.push_back(fila.indice());
    REQUIRE(fila.proxima());
  }
  for (int volta = 0; volta < 5; ++volta) {
    segunda.push_back(fila.indice());
    REQUIRE(fila.proxima());
  }
  CHECK(primeira == sorteada);
  CHECK(segunda == sorteada);
  CHECK(fila.ordem() == sorteada);
}

// O avanço manual não se prende ao modo de repetição da faixa.
TEST_CASE("repetir uma não prende o avanço manual") {
  auto fila = com_cinco();
  CHECK(fila.ir_para(2));
  fila.repetir(Repeticao::Uma);
  CHECK(fila.proxima());
  CHECK(fila.indice() == 3);
  CHECK(fila.anterior());
  CHECK(fila.indice() == 2);
}

// «todas» gira nos DOUS sentidos: no MPRIS este modo chama-se Playlist, e girar
// n'um sentido só é meio giro.
TEST_CASE("todas faz a fila girar nos dous sentidos") {
  auto fila = com_cinco();
  fila.repetir(Repeticao::Todas);
  CHECK(fila.ir_para(4));
  CHECK(fila.proxima());
  CHECK(fila.indice() == 0);
  CHECK(fila.anterior());
  CHECK(fila.indice() == 4);
}

// As duas bordas onde a conta estoura: sortear permutação de vector vazio, e
// tomar `ordem_.size() - 1` n'um vector sem elementos. Fila de uma faixa é a
// vizinha d'ellas, e é onde «todas» gira sobre si mesma sem sahir do logar.
TEST_CASE("os dous modos respondem em fila vazia e em fila de uma faixa") {
  mysong::nucleo::Fila vazia;
  vazia.embaralhar(true);
  CHECK(vazia.ordem().empty());
  CHECK_FALSE(vazia.proxima());
  CHECK_FALSE(vazia.anterior());
  vazia.repetir(Repeticao::Todas);
  CHECK_FALSE(vazia.proxima());
  CHECK_FALSE(vazia.anterior());

  mysong::nucleo::Fila uma;
  uma.junta("so.wav");
  uma.embaralhar(true);
  CHECK(uma.ordem().size() == 1);
  CHECK(uma.proxima());
  uma.repetir(Repeticao::Todas);
  CHECK(uma.proxima());
  CHECK(uma.indice() == 0);
  CHECK(uma.anterior());
  CHECK(uma.indice() == 0);
}

// A faixa juntada DURANTE o embaralhado entra no fim da permutação, e a
// permutação não se re-sorteia. Sem este caso, ordem_ e faixas_ podiam sahir de
// synchronia e o indice apontaria para assento que não ha.
TEST_CASE("juntar durante o embaralhado conserva a permutação inteira") {
  auto fila = com_cinco();
  fila.embaralhar(true);
  fila.junta("f.wav");
  REQUIRE(fila.ordem().size() == 6);
  std::vector<std::size_t> visitados = passeio(fila);
  CHECK(visitados.size() == 6);
  CHECK(visitados.back() == 5);  // a que chegou depois toca por ultimo
  std::sort(visitados.begin(), visitados.end());
  const std::vector<std::size_t> todos = {0, 1, 2, 3, 4, 5};
  CHECK(visitados == todos);
}

// Os dous modos são independentes do avanço manual.
TEST_CASE("os dous modos não se atropelam") {
  auto fila = com_cinco();
  fila.embaralhar(true);
  fila.repetir(Repeticao::Uma);
  const std::size_t assento = fila.indice();
  CHECK(fila.proxima());
  CHECK(fila.indice() != assento);
  CHECK(fila.embaralhado());
  CHECK(fila.repeticao() == Repeticao::Uma);
}

// LIGAR o que já está ligado é NADA. Sem a guarda, o pedido que todo cliente do
// MPRIS tem por inocuo re-sorteava a permutação no meio da passagem, e faixa que
// já tocara tornava a tocar antes de todas terem tocado. O caso anda METADE da
// permutação de proposito: é no meio d'ella que o defeito se vê, e nunca no
// principio, que é onde a estructura continua sã em qualquer das duas lavras.
TEST_CASE("ligar o embaralhar que já está ligado não move nada") {
  auto fila = com_cinco();
  fila.embaralhar(true);
  const std::vector<std::size_t> sorteada = fila.ordem();
  REQUIRE(sorteada.size() == 5);
  REQUIRE(fila.proxima());
  REQUIRE(fila.proxima());
  const std::size_t meio = fila.indice();

  fila.embaralhar(true);            // o pedido que se tem por inocuo
  CHECK(fila.ordem() == sorteada);  // a MESMA permutação
  CHECK(fila.indice() == meio);     // e o mesmo assento d'ella

  // E o resto da passagem esgota sem tornar ao que já tocou.
  std::vector<std::size_t> restam;
  for (std::size_t i = 3; i < sorteada.size(); ++i) {
    REQUIRE(fila.proxima());
    restam.push_back(fila.indice());
  }
  REQUIRE(restam.size() == 2);
  CHECK(restam[0] == sorteada[3]);
  CHECK(restam[1] == sorteada[4]);

  // Desligar e tornar a ligar RE-SORTEIA, e é o unico modo de o fazer: a faixa
  // corrente volta ao principio da permutação nova.
  fila.embaralhar(false);
  fila.embaralhar(true);
  CHECK(fila.ordem().front() == fila.indice());
}

TEST_CASE("avanço manual e natural percorrem ciclos completos sem repetir ativado") {
  for (bool embaralhar : {false, true}) {
    auto fila = com_cinco();
    fila.embaralhar(embaralhar);
    const auto primeira_volta = passeio(fila);
    REQUIRE(fila.proxima());
    CHECK(fila.indice() == primeira_volta.front());
    for (std::size_t i = 1; i <= fila.tamanho(); ++i) {
      REQUIRE(fila.avanca_apos_fim());
      CHECK(fila.indice() == primeira_volta[i % primeira_volta.size()]);
    }
  }
}

TEST_CASE("anterior fecha o ciclo na ordem normal e embaralhada em todos os modos") {
  for (auto modo : {Repeticao::Nenhuma, Repeticao::Uma, Repeticao::Todas}) {
    for (bool embaralhar : {false, true}) {
      auto fila = com_cinco();
      fila.embaralhar(embaralhar);
      fila.repetir(modo);
      const auto primeira = fila.indice();
      const auto ultima = embaralhar ? fila.ordem().back() : fila.tamanho() - 1;
      REQUIRE(fila.anterior());
      CHECK(fila.indice() == ultima);
      REQUIRE(fila.proxima());
      CHECK(fila.indice() == primeira);
    }
  }
}
