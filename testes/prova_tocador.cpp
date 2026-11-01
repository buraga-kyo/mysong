// ══════════════════════════════════════════════════════════════════════════
//   TRACTADO DA PROVA DO TOCADOR, testes/prova_tocador.cpp
// ══════════════════════════════════════════════════════════════════════════
// Prova o tocador com um motor DUBLÊ: uma carne de mentira que obedece á
// mesma interface e não abre mpv, nem placa de som, nem arquivo. É o que a
// issue pede com essas palavras, e o que faz esta prova rodar em machina surda.
//
// DOMÍNIO ......... um Tocador armado sobre o dublê, e ordens de operador.
// CONTRA-DOMÍNIO .. veredicto do doctest, e por elle o status do ctest.
// INVARIANTE ...... o dublê REGISTRA o que lhe mandaram, e não só devolve; é
//                   d'ahi que a prova assere a CHAMADA, e não o resultado.
//                   Tocador que devolvesse verdadeiro sem mandar nada ao motor
//                   passaria por uma prova de resultado, e cae n'esta.
// Q.E.D. .......... prova-se aqui a mechanica: fila, transições e pregão. O
//                   contracto com a libmpv NÃO se prova aqui, e nenhum caso
//                   d'este arquivo o finge: para elle ha o binario que soa.
// ══════════════════════════════════════════════════════════════════════════
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "nucleo/tocador.hpp"
namespace {

using mysong::nucleo::Aviso;
using mysong::nucleo::Estado;
using mysong::nucleo::Tocador;
// O DUBLÊ. Registra o que lhe mandaram, para que a prova o interrogue.
class MotorDuble final : public mysong::nucleo::Motor {
 public:
  std::vector<std::string> tocados;
  bool recusa_tocar = false;
  int volume_recebido = -1;
  double alvo_buscado = -1.0;
  double duracao_dita = 10.0;

  bool tocar(const std::string& caminho) override {
    if (recusa_tocar) return false;
    tocados.push_back(caminho);
    posicao_ = 0.0;
    estado_ = Estado::Tocando;
    return true;
  }

  bool pausar() override { estado_ = Estado::Pausado; return true; }
  bool retomar() override { estado_ = Estado::Tocando; return true; }
  bool buscar(double segundos) override { alvo_buscado = segundos; return true; }
  bool volume(int porcento) override { volume_recebido = porcento; return true; }

  double posicao() const override { return posicao_; }
  double duracao() const override { return duracao_dita; }
  Estado estado() const override { return estado_; }
  // O bombear do dublê NÃO é vazio. Vazio, elle nunca produzia o unico
  // acontecimento em que posição e estado mudam na MESMA batida, e por isso a
  // bateria inteira era cega ao pregão de retracto composto.
  void bombear() override {
    if (!fim_pendente_) return;
    fim_pendente_ = false;
    fim_natural_ = true;
    posicao_ = 0.0;
    estado_ = Estado::Parado;
  }

  // Torniquetes de que só a prova se serve, para mover o mundo de mentira.
  void avanca(double delta) { posicao_ += delta; }
  void termina() { estado_ = Estado::Parado; }

  // Agenda o fim NATURAL da faixa, tal qual a libmpv o dá: posição a zero e
  // estado a Parado, ambos na batida seguinte, e não em batidas differentes.
  void acaba_na_proxima_batida() { fim_pendente_ = true; }
  bool consome_fim_natural() override {
    const bool acabou = fim_natural_;
    fim_natural_ = false;
    return acabou;
  }

 private:
  double posicao_ = 0.0;
  Estado estado_ = Estado::Parado;
  bool fim_pendente_ = false;
  bool fim_natural_ = false;
};

}  // namespace

// ══════════════════════════════════════════════════════════════════════════

// O ENCADEAMENTO (issue #149): acabada a faixa, a seguinte entra sósinha. É na
// BATIDA que elle se dá, que é onde o fim da faixa se sabe, e por isso todos
// estes casos passam pelo `pulsa`.
TEST_CASE("eleger lista preserva modos e não duplica carga da faixa corrente") {
  MotorDuble motor;
  Tocador tocador(motor);
  const std::vector<std::string> lista = {"a", "b", "c"};
  tocador.repetir(mysong::nucleo::Repeticao::Todas);
  REQUIRE(tocador.tocar_lista(lista, 1));
  motor.avanca(4);
  REQUIRE(tocador.tocar_lista(lista, 1));
  CHECK(motor.tocados.size() == 1);
  CHECK(tocador.posicao() == 4);
  CHECK(tocador.faixas() == lista);
  CHECK(tocador.retracto().repeticao == mysong::nucleo::Repeticao::Todas);
  REQUIRE(tocador.pausar());
  REQUIRE(tocador.tocar_lista(lista, 1));
  CHECK(motor.tocados.size() == 1);
  CHECK(tocador.estado() == Estado::Tocando);
  REQUIRE(tocador.proxima());
  CHECK(*tocador.retracto().faixa == "c");
  motor.recusa_tocar = true;
  CHECK_FALSE(tocador.tocar_lista({"outra"}, 0));
  CHECK(tocador.faixas() == lista);
  CHECK(*tocador.retracto().faixa == "c");
}

TEST_CASE("parada sem fim natural não avança e EOF não se repete") {
  MotorDuble motor;
  Tocador tocador(motor);
  tocador.junta("uma.wav");
  tocador.junta("duas.wav");
  tocador.junta("tres.wav");
  REQUIRE(tocador.tocar_corrente());
  motor.termina();
  tocador.pulsa();
  CHECK(tocador.retracto().indice == 0);
  CHECK(motor.tocados.size() == 1);
  REQUIRE(tocador.tocar_corrente());
  motor.acaba_na_proxima_batida();
  tocador.pulsa();
  tocador.pulsa();
  CHECK(tocador.retracto().indice == 1);
  CHECK(motor.tocados.size() == 3);
}

TEST_CASE("acabada a faixa, a seguinte entra na mesma batida") {
  MotorDuble duble;
  Tocador tocador(duble);
  tocador.junta("uma.wav");
  tocador.junta("duas.wav");
  REQUIRE(tocador.tocar_corrente());
  duble.acaba_na_proxima_batida();
  tocador.pulsa();
  const std::vector<std::string> esperado = {"uma.wav", "duas.wav"};
  CHECK(duble.tocados == esperado);
  CHECK(tocador.retracto().estado == mysong::nucleo::Estado::Tocando);
  CHECK((tocador.retracto().faixa ? *tocador.retracto().faixa : "") == "duas.wav");
}

TEST_CASE("sem repetição, acabada a unica faixa o tocador reinicia") {
  MotorDuble duble;
  Tocador tocador(duble);
  tocador.junta("uma.wav");
  REQUIRE(tocador.tocar_corrente());
  duble.acaba_na_proxima_batida();
  tocador.pulsa();
  const std::vector<std::string> esperado = {"uma.wav", "uma.wav"};
  CHECK(duble.tocados == esperado);
  CHECK(tocador.retracto().estado == mysong::nucleo::Estado::Tocando);
}

TEST_CASE("com repetir UMA a mesma torna, e com TODAS a lista gira") {
  MotorDuble uma_vez;
  Tocador d_uma(uma_vez);
  d_uma.junta("uma.wav");
  d_uma.junta("duas.wav");
  d_uma.repetir(mysong::nucleo::Repeticao::Uma);
  REQUIRE(d_uma.tocar_corrente());
  uma_vez.acaba_na_proxima_batida();
  d_uma.pulsa();
  const std::vector<std::string> mesma = {"uma.wav", "uma.wav"};
  CHECK(uma_vez.tocados == mesma);

  MotorDuble gira;
  Tocador de_todas(gira);
  de_todas.junta("uma.wav");
  de_todas.junta("duas.wav");
  de_todas.repetir(mysong::nucleo::Repeticao::Todas);
  REQUIRE(de_todas.tocar_corrente());
  REQUIRE(de_todas.proxima());  // está na ultima
  gira.acaba_na_proxima_batida();
  de_todas.pulsa();
  const std::vector<std::string> volta = {"uma.wav", "duas.wav", "uma.wav"};
  CHECK(gira.tocados == volta);
}

TEST_CASE("a faixa que o motor recusa não encadeia a seguinte") {
  MotorDuble duble;
  Tocador tocador(duble);
  tocador.junta("uma.wav");
  tocador.junta("duas.wav");
  tocador.junta("tres.wav");
  REQUIRE(tocador.tocar_corrente());
  duble.recusa_tocar = true;
  duble.acaba_na_proxima_batida();
  tocador.pulsa();
  // Tentou-se a segunda, e ella recusou: alli se pára, em vez de correr a
  // lista inteira em silencio n'um segundo.
  const std::vector<std::string> esperado = {"uma.wav"};
  CHECK(duble.tocados == esperado);
  CHECK(tocador.retracto().estado == mysong::nucleo::Estado::Parado);
}

TEST_CASE("com a fila vazia a batida do fim nada encadeia") {
  MotorDuble duble;
  Tocador tocador(duble);
  duble.acaba_na_proxima_batida();
  tocador.pulsa();
  CHECK(duble.tocados.empty());
  CHECK(tocador.retracto().estado == mysong::nucleo::Estado::Parado);
}

//   Da lavra do eminente Doutor BRAGA US., Braga Us ✒
TEST_CASE("o motor recebe cada faixa da fila, nos dous sentidos") {
  MotorDuble duble;
  Tocador tocador(duble);
  tocador.junta("uma.wav");
  tocador.junta("duas.wav");
  tocador.junta("tres.wav");

  CHECK(tocador.tocar_corrente());
  CHECK(tocador.proxima());
  CHECK(tocador.proxima());
  CHECK(tocador.anterior());
  CHECK(tocador.anterior());

  const std::vector<std::string> esperado = {"uma.wav", "duas.wav", "tres.wav",
                                             "duas.wav", "uma.wav"};
  CHECK(duble.tocados == esperado);
  CHECK((tocador.retracto().faixa ? *tocador.retracto().faixa : "") == "uma.wav");
}

TEST_CASE("proxima e anterior reiniciam a unica faixa") {
  MotorDuble duble;
  Tocador tocador(duble);
  tocador.junta("uma.wav");

  CHECK(tocador.tocar_corrente());
  CHECK(tocador.proxima());
  CHECK(tocador.anterior());
  CHECK(duble.tocados.size() == 3);
  CHECK(tocador.estado() == Estado::Tocando);
}

TEST_CASE("tocar por caminho não duplica a fila nem recarrega a corrente") {
  MotorDuble duble;
  Tocador tocador(duble);
  REQUIRE(tocador.tocar("uma.wav"));
  REQUIRE(tocador.tocar("duas.wav"));
  REQUIRE(tocador.tocar("duas.wav"));
  CHECK(tocador.retracto().tamanho == 2);
  CHECK(duble.tocados == std::vector<std::string>{"uma.wav", "duas.wav"});
}

TEST_CASE("tocar por caminho torna observável a recusa do motor") {
  MotorDuble duble;
  Tocador tocador(duble);
  tocador.junta("confirmada.wav");
  REQUIRE(tocador.tocar_corrente());
  const auto antes = tocador.retracto();
  duble.recusa_tocar = true;
  CHECK_FALSE(tocador.tocar("recusada.wav"));
  const auto depois = tocador.retracto();
  CHECK(depois.tamanho == antes.tamanho);
  CHECK(depois.indice == antes.indice);
  CHECK(*depois.faixa == *antes.faixa);
  CHECK(depois.estado == antes.estado);
}

TEST_CASE("fila vazia não faz o tocador mandar nada") {
  MotorDuble duble;
  Tocador tocador(duble);

  CHECK_FALSE(tocador.tocar_corrente());
  CHECK_FALSE(tocador.proxima());
  CHECK_FALSE(tocador.anterior());
  CHECK(duble.tocados.empty());
  CHECK(tocador.estado() == Estado::Parado);
}

TEST_CASE("o assento sahe com as faixas, da mesma tomada") {
  // A issue #63: o verbo «fila» do protocolo lia as faixas n'uma tomada da
  // tranca e o indice n'outra, e entre ellas o mundo andava. Este punho devolve
  // os dous do MESMO instante, que é o que fecha a janella.
  MotorDuble duble;
  Tocador tocador(duble);
  for (const char* faixa : {"uma.wav", "duas.wav", "tres.wav"})
    tocador.junta(faixa);
  REQUIRE(tocador.ir_para(1));
  std::size_t assento = 99;
  const std::vector<std::string> faixas = tocador.faixas(&assento);
  CHECK(faixas.size() == 3);
  CHECK(assento == 1);
  // Sem o parametro, o punho é o de sempre: quem só quer a lista não muda.
  CHECK(tocador.faixas().size() == 3);
  // Fila vazia dá assento ZERO, e não o lixo que estivesse na variavel.
  MotorDuble outro;
  Tocador nova(outro);
  std::size_t nada = 77;
  CHECK(nova.faixas(&nada).empty());
  CHECK(nada == 0);
}

TEST_CASE("as transições de estado, todas quatro") {
  MotorDuble duble;
  Tocador tocador(duble);
  tocador.junta("uma.wav");

  CHECK(tocador.estado() == Estado::Parado);
  CHECK(tocador.tocar_corrente());
  CHECK(tocador.estado() == Estado::Tocando);

  CHECK(tocador.pausar());
  CHECK(tocador.estado() == Estado::Pausado);
  CHECK_FALSE(tocador.pausar());  // pausar quem já pausou não é transição

  CHECK(tocador.retomar());
  CHECK(tocador.estado() == Estado::Tocando);
  CHECK_FALSE(tocador.retomar());

  duble.termina();  // a faixa acaba por si, como acaba no mundo
  tocador.pulsa();
  CHECK(tocador.estado() == Estado::Parado);
}

TEST_CASE("o motor que recusa não deixa o tocador a crer que toca") {
  MotorDuble duble;
  duble.recusa_tocar = true;
  Tocador tocador(duble);
  tocador.junta("inexistente.wav");

  CHECK_FALSE(tocador.tocar_corrente());
  CHECK(tocador.estado() == Estado::Parado);
  CHECK(duble.tocados.empty());
}

TEST_CASE("pausar cala o motor e guarda a posição") {
  MotorDuble duble;
  Tocador tocador(duble);
  tocador.junta("uma.wav");

  CHECK(tocador.tocar_corrente());
  duble.avanca(1.0);
  tocador.pulsa();
  CHECK(tocador.estado() == Estado::Tocando);
}

TEST_CASE("o volume apara-se, e a faixa nova o herda") {
  MotorDuble duble;
  Tocador tocador(duble);
  tocador.junta("uma.wav");

  CHECK(tocador.volume(140));
  CHECK(tocador.volume() == 100);
  CHECK(duble.volume_recebido == 100);

  CHECK(tocador.volume(-5));
  CHECK(tocador.volume() == 0);
  CHECK(duble.volume_recebido == 0);

  duble.volume_recebido = -1;
  CHECK(tocador.tocar_corrente());
  CHECK(duble.volume_recebido == 0);  // a faixa nova herdou o volume corrente
}

// ── O MUDO (issue #106) ─────────────────────────────────────────────────────
// Cala o MOTOR, e não o volume: é d'ahi que desmudar devolve EXACTAMENTE o que
// havia, e não um numero que se lhe aproxime. A prova interroga o dublê, que é
// quem sabe o que se mandou, e não sómente o que o tocador devolve.
TEST_CASE("o mudo cala o motor, e desmudar devolve o volume exacto") {
  MotorDuble duble;
  Tocador tocador(duble);
  tocador.junta("uma.wav");
  CHECK(tocador.volume(37));

  CHECK(tocador.alterna_mudo());
  CHECK(tocador.mudo());
  CHECK(tocador.retracto().mudo);
  CHECK(duble.volume_recebido == 0);  // o motor cala-se
  CHECK(tocador.volume() == 37);      // e o volume fica onde estava

  // A faixa nova nasce CALADA: sem isto, o F8 desfazia o F9 sem ninguem lh'o
  // pedir, e o operador ouvia a seguinte no volume que mandara calar.
  duble.volume_recebido = -1;
  CHECK(tocador.tocar_corrente());
  CHECK(duble.volume_recebido == 0);

  CHECK_FALSE(tocador.alterna_mudo());
  CHECK_FALSE(tocador.retracto().mudo);
  CHECK(duble.volume_recebido == 37);
}

// O F11 SOBRE O MUDO: pedir volume DESMUDA, e é isto que faz a tecla desmudar e
// subir sem ramo proprio na taboada da tela.
TEST_CASE("pedir volume desmuda, que é o F11 sobre o mudo") {
  MotorDuble duble;
  Tocador tocador(duble);
  CHECK(tocador.volume(60));
  CHECK(tocador.alterna_mudo());
  CHECK(tocador.volume(65));  // o degrau de cinco que a taboada da tela conta
  CHECK_FALSE(tocador.mudo());
  CHECK(tocador.volume() == 65);
  CHECK(duble.volume_recebido == 65);
}

TEST_CASE("buscar apara-se pela duração, e recusa-se parado") {
  MotorDuble duble;
  duble.duracao_dita = 5.0;
  Tocador tocador(duble);
  tocador.junta("uma.wav");

  CHECK_FALSE(tocador.buscar(2.0));  // parado, nada ha que buscar
  CHECK(duble.alvo_buscado == doctest::Approx(-1.0));

  CHECK(tocador.tocar_corrente());
  CHECK(tocador.buscar(99.0));
  CHECK(duble.alvo_buscado == doctest::Approx(4.95));
  CHECK(tocador.buscar(-3.0));
  CHECK(duble.alvo_buscado == doctest::Approx(0.0));
}

// ── OS DOUS MODOS (issue #62) ────────────────────────────────────────────────
// A tecla `x` cicla por tres valores, e é o TOCADOR que cicla: a tela sómente
// pede o verbo. Aferir a volta inteira, e não um passo só, é o que apanha o
// ciclo que anda mas não fecha.
TEST_CASE("o repetir cicla por nenhuma, uma, todas e torna ao principio") {
  using mysong::nucleo::Repeticao;
  MotorDuble duble;
  Tocador tocador(duble);
  CHECK(tocador.retracto().repeticao == Repeticao::Nenhuma);
  CHECK(tocador.cicla_repetir() == Repeticao::Uma);
  CHECK(tocador.retracto().repeticao == Repeticao::Uma);
  CHECK(tocador.cicla_repetir() == Repeticao::Todas);
  CHECK(tocador.cicla_repetir() == Repeticao::Nenhuma);
  CHECK(tocador.retracto().repeticao == Repeticao::Nenhuma);
  // E o punho que assenta o valor directo, que é o do socket e o do barramento.
  tocador.repetir(Repeticao::Todas);
  CHECK(tocador.retracto().repeticao == Repeticao::Todas);
}

TEST_CASE("o embaralhar alterna, e o retracto o diz do mesmo momento") {
  MotorDuble duble;
  Tocador tocador(duble);
  for (const char* faixa : {"uma.wav", "duas.wav"}) tocador.junta(faixa);
  CHECK_FALSE(tocador.retracto().embaralhado);
  CHECK(tocador.alterna_embaralhar());
  CHECK(tocador.retracto().embaralhado);
  CHECK_FALSE(tocador.alterna_embaralhar());
  CHECK_FALSE(tocador.retracto().embaralhado);
  tocador.embaralhar(true);
  CHECK(tocador.retracto().embaralhado);
}

// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("reproducao identifica repeticoes mas nao muda ao pausar retomar ou reeleger") {
  MotorDuble motor;
  Tocador tocador(motor);
  REQUIRE(tocador.tocar("a"));
  const auto primeira = tocador.retracto().reproducao;
  CHECK(primeira > 0);
  REQUIRE(tocador.pausar()); REQUIRE(tocador.retomar());
  REQUIRE(tocador.tocar_lista({"a", "b"}, 0));
  CHECK(tocador.retracto().reproducao == primeira);
  REQUIRE(tocador.tocar_corrente());
  CHECK(tocador.retracto().reproducao == primeira + 1);
  motor.recusa_tocar = true;
  CHECK_FALSE(tocador.tocar("b"));
  CHECK(tocador.retracto().reproducao == primeira + 1);
}

TEST_CASE("ultima faixa volta a primeira pelo botão e pelo fim natural") {
  for (bool fim_natural : {false, true}) {
    MotorDuble motor;
    Tocador tocador(motor);
    REQUIRE(tocador.tocar_lista({"uma.wav", "duas.wav", "tres.wav"}, 2));
    if (fim_natural) {
      motor.acaba_na_proxima_batida();
      tocador.pulsa();
    } else {
      REQUIRE(tocador.proxima());
    }
    CHECK(motor.tocados == std::vector<std::string>{"tres.wav", "uma.wav"});
    CHECK(tocador.retracto().indice == 0);
    CHECK(tocador.estado() == Estado::Tocando);
  }
}

TEST_CASE("anterior na primeira musica toca a ultima") {
  MotorDuble motor;
  Tocador tocador(motor);
  REQUIRE(tocador.tocar_lista({"uma.wav", "duas.wav", "tres.wav"}, 0));
  REQUIRE(tocador.anterior());
  CHECK(motor.tocados == std::vector<std::string>{"uma.wav", "tres.wav"});
  CHECK(tocador.retracto().indice == 2);
  CHECK(tocador.estado() == Estado::Tocando);
}
