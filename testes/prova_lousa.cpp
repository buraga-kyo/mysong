// ══════════════════════════════════════════════════════════════════════════
//   PROVA DA LOUSA, testes/prova_lousa.cpp
// ══════════════════════════════════════════════════════════════════════════
// O protocolo do Überzug++, a conta do rectangulo e a decisão da alavanca,
// tudo sem X11 vivo e sem se erguer processo algum: as tres cousas são
// funcções puras, e é justamente para isto que ellas o são.
// ══════════════════════════════════════════════════════════════════════════
#include <doctest/doctest.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <signal.h>
#include <unistd.h>

#include "nucleo/ajustes.hpp"
#include "nucleo/capa.hpp"
#include "nucleo/lousa.hpp"

namespace nu = mysong::nucleo;

namespace {

// A COVA: directorio temporario proprio, apagado ao sahir. Repete o molde do
// prova_capa em logar de o partilhar: cabeçalho de prova não ha n'esta Casa, e
// duas provas a dependerem de um terceiro arquivo collidiriam entre lavras.
class Cova {
 public:
  Cova() {
    caminho_ = std::filesystem::temp_directory_path() /
               ("mysong-lousa-" + std::to_string(::getpid()) + "-" +
                std::to_string(++semente_));
    std::filesystem::create_directories(caminho_);
  }
  ~Cova() {
    std::error_code erro;
    std::filesystem::remove_all(caminho_, erro);
  }
  Cova(const Cova&) = delete;
  Cova& operator=(const Cova&) = delete;
  const std::filesystem::path& raiz() const { return caminho_; }

 private:
  std::filesystem::path caminho_;
  static int semente_;
};

int Cova::semente_ = 0;

// Um JPEG de cabeçalho só, octeto a octeto: a guarda, um JFIF pelo meio, e o
// SOF0 com setecentos e vinte por mil duzentos e oitenta. Chamar o ffmpeg aqui
// seria trocar a prova da medida por uma prova do ffmpeg.
const std::string& jpeg_de_cabecalho() {
  static const unsigned char kCrus[] = {
      0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 'J', 'F',  'I',  'F',  0,   1, 1,
      0,    0,    1,    0,    1,    0,    0,   0xFF, 0xC0, 0x00, 0x11, 8, 0x02,
      0xD0, 0x05, 0x00, 3,    1,    0x22, 0,   2,    0x11, 1,    3,   0x11, 1};
  static const std::string kOctetos(reinterpret_cast<const char*>(kCrus),
                                    sizeof kCrus);
  return kOctetos;
}

// E um PNG de cabeçalho só: a guarda, e o IHDR com quinhentos por quatrocentos.
const std::string& png_de_cabecalho() {
  static const unsigned char kCrus[] = {
      0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 13,
      'I',  'H', 'D', 'R', 0,    0,    0x01, 0xF4, 0, 0, 1, 0x90};
  static const std::string kOctetos(reinterpret_cast<const char*>(kCrus),
                                    sizeof kCrus);
  return kOctetos;
}


// resolvido, o arquivo e o ambiente pela escada de precedencia, sem disco
// algum. É o arranjo do prova_ajustes, repetido aqui para que a chave da lousa
// se prove ao lado da lousa e não no meio de uma prova alheia.
nu::Ajustes resolvido(std::string_view arquivo, nu::Degraus degraus) {
  nu::Ajustes ajustes;
  degraus.arquivo = nu::ler_pares(arquivo, &ajustes);
  nu::resolver(degraus, "/padrao", [](const std::filesystem::path&) { return true; },
               &ajustes);
  return ajustes;
}

struct CanoGovernado {
  CanoGovernado() = default;
  explicit CanoGovernado(std::vector<ssize_t> plano)
      : respostas(std::move(plano)) {}
  std::vector<ssize_t> respostas;
  std::size_t proxima = 0;
  std::string recebido;

  ssize_t escreve(std::string_view bytes) {
    const ssize_t resposta = proxima < respostas.size()
                                  ? respostas[proxima++]
                                  : static_cast<ssize_t>(bytes.size());
    if (resposta < 0) {
      errno = resposta == -2 ? EPIPE : EAGAIN;
      return -1;
    }
    const std::size_t quantos = std::min<std::size_t>(resposta, bytes.size());
    recebido.append(bytes.data(), quantos);
    return static_cast<ssize_t>(quantos);
  }
};

}  // namespace

TEST_CASE("o escoadouro conclue uma linha inteira") {
  CanoGovernado cano;
  nu::EscoadouroDaLousa saida(
      [&](std::string_view bytes) { return cano.escreve(bytes); });
  CHECK(saida.deseja("capa", "add\n", true));
  CHECK(cano.recebido == "add\n");
  CHECK(saida.concluidas() == 1);
  CHECK_FALSE(saida.pendente());
}

TEST_CASE("movimento depois da entrega não conta substituição") {
  CanoGovernado cano;
  nu::EscoadouroDaLousa saida(
      [&](std::string_view bytes) { return cano.escreve(bytes); });
  CHECK(saida.deseja("capa", "primeira\n", true));
  CHECK(saida.deseja("capa", "segunda\n", true));
  CHECK(saida.substituidas() == 0);
  CHECK(saida.concluidas() == 2);
}

TEST_CASE("EAGAIN conserva a linha para a drenagem seguinte") {
  CanoGovernado cano({-1});
  nu::EscoadouroDaLousa saida(
      [&](std::string_view bytes) { return cano.escreve(bytes); });
  CHECK_FALSE(saida.deseja("capa", "add\n", true));
  CHECK(saida.pendente());
  CHECK(saida.drena());
  CHECK(cano.recebido == "add\n");
  CHECK(saida.falhas() == 0);
}

TEST_CASE("escripta parcial continua do octeto exacto") {
  CanoGovernado cano({2, -1});
  nu::EscoadouroDaLousa saida(
      [&](std::string_view bytes) { return cano.escreve(bytes); });
  CHECK_FALSE(saida.deseja("capa", "abcdef\n", true));
  CHECK(cano.recebido == "ab");
  CHECK(saida.drena());
  CHECK(cano.recebido == "abcdef\n");
  CHECK(saida.concluidas() == 1);
}

TEST_CASE("tres ordens por começar deixam sahir sómente a ultima") {
  CanoGovernado cano({-1, -1});
  nu::EscoadouroDaLousa saida(
      [&](std::string_view bytes) { return cano.escreve(bytes); });
  CHECK_FALSE(saida.deseja("capa", "um\n", true));
  CHECK_FALSE(saida.deseja("capa", "dous\n", true));
  CHECK(saida.deseja("capa", "tres\n", true));
  CHECK(cano.recebido == "tres\n");
  CHECK(saida.substituidas() == 2);
}

TEST_CASE("linha partida acaba antes da vontade mais nova") {
  CanoGovernado cano({2, -1});
  nu::EscoadouroDaLousa saida(
      [&](std::string_view bytes) { return cano.escreve(bytes); });
  CHECK_FALSE(saida.deseja("capa", "velha\n", true));
  CHECK(saida.deseja("capa", "nova\n", true));
  CHECK(cano.recebido == "velha\nnova\n");
  CHECK(saida.concluidas() == 2);
}

TEST_CASE("por ainda não começado seguido de tirar não escreve") {
  CanoGovernado cano({-1});
  nu::EscoadouroDaLousa saida(
      [&](std::string_view bytes) { return cano.escreve(bytes); });
  CHECK_FALSE(saida.deseja("capa", "add\n", true));
  CHECK(saida.deseja("capa", "remove\n", false));
  CHECK(cano.recebido.empty());
  CHECK_FALSE(saida.pendente());
}

TEST_CASE("duas identidades não apagam a vontade uma da outra") {
  CanoGovernado cano({-1});
  nu::EscoadouroDaLousa saida(
      [&](std::string_view bytes) { return cano.escreve(bytes); });
  CHECK_FALSE(saida.deseja("capa", "capa\n", true));
  CHECK(saida.deseja("letra", "letra\n", true));
  CHECK(cano.recebido == "capa\nletra\n");
  CHECK(saida.concluidas() == 2);
}

TEST_CASE("ordem concluida e repetida não torna ao cano") {
  CanoGovernado cano;
  nu::EscoadouroDaLousa saida(
      [&](std::string_view bytes) { return cano.escreve(bytes); });
  CHECK(saida.deseja("capa", "add\n", true));
  CHECK(saida.deseja("capa", "add\n", true));
  CHECK(cano.recebido == "add\n");
  CHECK(saida.concluidas() == 1);
}

TEST_CASE("EPIPE torna a sahida indisponivel e conta perda real") {
  CanoGovernado cano({-2});
  nu::EscoadouroDaLousa saida(
      [&](std::string_view bytes) { return cano.escreve(bytes); });
  CHECK_FALSE(saida.deseja("capa", "add\n", true));
  CHECK(saida.falhou());
  CHECK(saida.falhas() == 1);
  CHECK_FALSE(saida.drena());
}

TEST_CASE("a ordem de pôr traz o rectangulo e o caminho n'uma linha de JSON") {
  CHECK(nu::ordem_de_por("capa", "/tmp/a.jpg", 10, 5, 40, 12) ==
        "{\"action\":\"add\",\"identifier\":\"capa\",\"x\":10,\"y\":5,"
        "\"max_width\":40,\"max_height\":12,\"path\":\"/tmp/a.jpg\",\"scaler\":\"fit_contain\"}\n");
}

TEST_CASE("a ordem de tirar nomeia sómente a identidade") {
  CHECK(nu::ordem_de_tirar("capa") ==
        "{\"action\":\"remove\",\"identifier\":\"capa\"}\n");
}

TEST_CASE("aspa no caminho escapa-se e não parte a linha ao meio") {
  const std::string ordem =
      nu::ordem_de_por("capa", "/tmp/o \"melhor\"/a.jpg", 0, 0, 1, 1);
  CHECK(ordem.find("\\\"melhor\\\"") != std::string::npos);
  CHECK(std::count(ordem.begin(), ordem.end(), '\n') == 1);
}

TEST_CASE("a barra invertida e o de controle vão na fórma que a norma pede") {
  CHECK(nu::escapado_em_json("a\\b") == "a\\\\b");
  CHECK(nu::escapado_em_json(std::string("a\x01"
                                         "b")) == "a\\u0001b");
  CHECK(nu::escapado_em_json("Música") == "Música");  // o UTF-8 passa inteiro
}

TEST_CASE("a capa de dezaseis por nove deixa fileiras para o espectro") {
  // A célulla é de nove por vinte pixeis: 1280 por 720 em quarenta collunhas
  // pede 40*720*9 / (1280*20), que é 10,125, e arredonda para onze linhas.
  const nu::Retangulo qual =
      nu::rectangulo_da_capa({1280, 720}, 40, 21, nu::CELLULA_DA_CASA);
  CHECK(qual.collunas == 40);
  CHECK(qual.linhas == 11);
}

TEST_CASE("a capa quadrada em tecto baixo encolhe a largura") {
  // 500 por 500 em quarenta collunhas pediria dezoito linhas, e cabem.
  CHECK(nu::rectangulo_da_capa({500, 500}, 40, 21, nu::CELLULA_DA_CASA).linhas ==
        18);
  // Com tecto de dez linhas, a altura manda: 10*500*20 / (500*9) dá 22,2, que
  // arredonda para vinte e tres collunhas, e a proporção fica guardada.
  const nu::Retangulo baixo =
      nu::rectangulo_da_capa({500, 500}, 40, 10, nu::CELLULA_DA_CASA);
  CHECK(baixo.collunas == 23);
  CHECK(baixo.linhas == 10);
}

TEST_CASE("medida por ler toma o tecto inteiro") {
  const nu::Retangulo qual =
      nu::rectangulo_da_capa({0, 0}, 40, 21, nu::CELLULA_DA_CASA);
  CHECK(qual.collunas == 40);
  CHECK(qual.linhas == 21);
}

TEST_CASE("painel de largura zero não pede rectangulo algum") {
  const nu::Retangulo qual =
      nu::rectangulo_da_capa({1280, 720}, 0, 21, nu::CELLULA_DA_CASA);
  CHECK(qual.collunas == 0);
  CHECK(qual.linhas == 0);
}

TEST_CASE("a medida do JPEG acha o SOF depois do JFIF") {
  const nu::Medida qual = nu::medida_da_imagem(jpeg_de_cabecalho());
  CHECK(qual.largura == 1280);
  CHECK(qual.altura == 720);
}

TEST_CASE("a medida do PNG lê-se do IHDR") {
  const nu::Medida qual = nu::medida_da_imagem(png_de_cabecalho());
  CHECK(qual.largura == 500);
  CHECK(qual.altura == 400);
}

TEST_CASE("octetos que não são imagem medem zero e não lançam") {
  CHECK(nu::medida_da_imagem("nao e imagem alguma").largura == 0);
  CHECK(nu::medida_da_imagem("").altura == 0);
  CHECK(nu::medida_da_imagem("\xFF\xD8truncado").largura == 0);
}

TEST_CASE("a chave do arquivo de capa sahe do conteudo") {
  CHECK(nu::somma_dos_octetos("a").size() == 16);
  CHECK(nu::somma_dos_octetos("a") == nu::somma_dos_octetos("a"));
  CHECK(nu::somma_dos_octetos("a") != nu::somma_dos_octetos("b"));
}

TEST_CASE("a extensão da capa sahe do formato e não do nome") {
  CHECK(nu::extensao_da_capa(jpeg_de_cabecalho()) == "jpg");
  CHECK(nu::extensao_da_capa(png_de_cabecalho()) == "png");
  CHECK(nu::extensao_da_capa("nao e imagem alguma").empty());
}

TEST_CASE("o arquivo da capa mora debaixo do cache do operador") {
  // A variavel repõe-se ao sahir: a bateria corre n'um processo só, e deixar
  // ambiente mudado por traz seria prova a governar prova.
  const char* const antes = std::getenv("XDG_CACHE_HOME");
  const std::string guardado = antes == nullptr ? std::string() : antes;
  ::setenv("XDG_CACHE_HOME", "/tmp/pa-cache-da-prova", 1);
  const std::filesystem::path onde =
      nu::caminho_da_capa_em_cache(jpeg_de_cabecalho());
  CHECK(onde.parent_path() ==
        std::filesystem::path("/tmp/pa-cache-da-prova/mysong/capas"));
  CHECK(onde.extension() == ".jpg");
  CHECK(nu::caminho_da_capa_em_cache("nao e imagem alguma").empty());
  if (antes == nullptr)
    ::unsetenv("XDG_CACHE_HOME");
  else
    ::setenv("XDG_CACHE_HOME", guardado.c_str(), 1);
}

TEST_CASE("a alavanca desligada vence o mundo inteiro") {
  const nu::Parecer qual =
      nu::parecer_da_lousa(nu::ModoDaLousa::Nao, true, true);
  CHECK_FALSE(qual.de_pe);
  CHECK(qual.razao == "desligada pelo ajuste: lousa = nao");
}

TEST_CASE("sem o programa a lousa não se ergue nem por vontade d'elle") {
  CHECK_FALSE(nu::parecer_da_lousa(nu::ModoDaLousa::Auto, true, false).de_pe);
  CHECK_FALSE(nu::parecer_da_lousa(nu::ModoDaLousa::Sim, true, false).de_pe);
}

TEST_CASE("o sim salta a pergunta do DISPLAY e o auto não") {
  CHECK_FALSE(nu::parecer_da_lousa(nu::ModoDaLousa::Auto, false, true).de_pe);
  CHECK(nu::parecer_da_lousa(nu::ModoDaLousa::Sim, false, true).de_pe);
  CHECK(nu::parecer_da_lousa(nu::ModoDaLousa::Auto, true, true).de_pe);
}

TEST_CASE("a linha do diagnostico diz a versão de pé e a razão deitada") {
  const nu::Parecer de_pe = nu::parecer_da_lousa(nu::ModoDaLousa::Auto, true, true);
  CHECK(nu::texto_da_lousa(de_pe, "ueberzugpp 2.9.8") ==
        "\n  lousa: ueberzugpp 2.9.8, X11\n");
  const nu::Parecer deitada =
      nu::parecer_da_lousa(nu::ModoDaLousa::Nao, true, true);
  CHECK(nu::texto_da_lousa(deitada, "ueberzugpp 2.9.8") ==
        "\n  lousa: desligada pelo ajuste: lousa = nao\n");
}

TEST_CASE("a chave lousa lê-se do arquivo e o ambiente ganha d'ella") {
  CHECK(nu::chave_da_lousa(nu::ModoDaLousa::Nao) == "nao");
  CHECK(resolvido("lousa = nao\n", {}).lousa.valor == nu::ModoDaLousa::Nao);
  nu::Degraus degraus;
  degraus.lousa_do_ambiente = "sim";
  const nu::Ajustes ganhou = resolvido("lousa = nao\n", degraus);
  CHECK(ganhou.lousa.valor == nu::ModoDaLousa::Sim);
  CHECK(ganhou.lousa.origem == nu::Origem::Ambiente);
  CHECK(nu::texto_dos_ajustes(ganhou).find("lousa") != std::string::npos);
}

TEST_CASE("palavra torta na chave lousa queixa-se e não tranca a porta") {
  const nu::Ajustes doente = resolvido("lousa = talvez\n", {});
  CHECK(doente.lousa.valor == nu::ModoDaLousa::Auto);
  REQUIRE(doente.queixas.size() == 1u);
  CHECK(doente.queixas.front().find("lousa") != std::string::npos);
  nu::Degraus tortos;
  tortos.lousa_do_ambiente = "talvez";
  const nu::Ajustes ambiente = resolvido("", tortos);
  REQUIRE(ambiente.queixas.size() == 1u);
  CHECK(ambiente.queixas.front().find("MYSONG_LOUSA") != std::string::npos);
}

TEST_CASE("a formosura da capa permanece incólume à evasão do foco") {
  /*
   * Ilustres confrades, a tese outrora advogada afirmava que a evasão do foco 
   * impunha a imediata destituição da gravura (a capa). Contudo, demonstrou-se 
   * empiricamente que este zelo excessivo corrompia a estética da obra, reduzindo-a 
   * a um infeliz arranjo de pixeis na tela paralela. 
   * 
   * Sob a nova e auspiciosa doutrina geométrica, a formosura resiste! A capa 
   * é disposta (OrdemDaCapa::Poe) mesmo quando o operador contempla outros 
   * horizontes (foco_dentro = false), desde que o alicerce (lousa, arquivo e caixa) 
   * se faça presente.
   */
  CHECK(nu::ordem_da_capa(true, false, true, true) == nu::OrdemDaCapa::Poe);
  CHECK(nu::ordem_da_capa(true, true, true, true) == nu::OrdemDaCapa::Poe);
}

TEST_CASE("lousa deitada, faixa sem capa e caixa por pintar tambem tiram") {
  CHECK(nu::ordem_da_capa(false, true, true, true) == nu::OrdemDaCapa::Tira);
  CHECK(nu::ordem_da_capa(true, true, false, true) == nu::OrdemDaCapa::Tira);
  CHECK(nu::ordem_da_capa(true, true, true, false) == nu::OrdemDaCapa::Tira);
}

TEST_CASE("o arquivario acha a capa ao lado e mede-a sem escrever nada") {
  const Cova cova;
  const std::filesystem::path faixa = cova.raiz() / "01 - Tear.mp3";
  { std::ofstream(faixa, std::ios::binary) << "\xFF\xFB\x90\x00"; }
  { std::ofstream(cova.raiz() / "cover.png", std::ios::binary)
        << png_de_cabecalho(); }
  nu::Arquivario arquivario;
  const nu::ArquivoDaCapa& achado = arquivario.de(faixa);
  CHECK(achado.caminho == cova.raiz() / "cover.png");
  CHECK(achado.medida.largura == 500);
  CHECK(achado.medida.altura == 400);
  // Capa AO LADO não vae ao cache: o arquivo já existe onde o operador o poz.
  CHECK(arquivario.quantos_escriptos() == 0);
}

TEST_CASE("a capa embutida vae ao cache uma vez, e a segunda vista não escreve") {
  const Cova cova;
  const std::filesystem::path faixa = cova.raiz() / "01 - Tear.mp3";
  { std::ofstream(faixa, std::ios::binary) << "\xFF\xFB\x90\x00"; }
  REQUIRE(nu::embute_arte(faixa, png_de_cabecalho()));
  const char* const antes = std::getenv("XDG_CACHE_HOME");
  const std::string guardado = antes == nullptr ? std::string() : antes;
  ::setenv("XDG_CACHE_HOME", (cova.raiz() / "cache").c_str(), 1);
  {
    nu::Arquivario arquivario;
    const std::filesystem::path onde = arquivario.de(faixa).caminho;
    REQUIRE_FALSE(onde.empty());
    CHECK(std::filesystem::exists(onde));
    CHECK(std::filesystem::file_size(onde) == png_de_cabecalho().size());
    CHECK(arquivario.quantos_escriptos() == 1);
    arquivario.de(faixa);  // memoizado: não torna a abrir a etiqueta
    CHECK(arquivario.quantos_escriptos() == 1);
    // E arquivario NOVO acha o arquivo já escripto, e não o reescreve: é a
    // propriedade do nome que vem do conteudo, e é ella que faz o cache valer
    // de uma corrida para a outra.
    nu::Arquivario outro;
    CHECK(outro.de(faixa).caminho == onde);
    CHECK(outro.quantos_escriptos() == 0);
    // Rasto algum do temporario da escripta atomica fica para traz.
    CHECK(std::distance(std::filesystem::directory_iterator(onde.parent_path()),
                        std::filesystem::directory_iterator()) == 1);
  }
  if (antes == nullptr)
    ::unsetenv("XDG_CACHE_HOME");
  else
    ::setenv("XDG_CACHE_HOME", guardado.c_str(), 1);
}

TEST_CASE("a lousa amarra os quatro signaes de sahida que se apanham") {
  CHECK(nu::signal_amarrado(SIGHUP));
  CHECK(nu::signal_amarrado(SIGINT));
  CHECK(nu::signal_amarrado(SIGQUIT));
  CHECK(nu::signal_amarrado(SIGTERM));
  CHECK(nu::signaes_da_lousa().size() == 4u);
}

TEST_CASE("os que se não podem apanhar ficam de fóra da lista") {
  // Pedil-os ao systema seria um «não» calado, e a lista passaria a promettr o
  // que não cumpre. Contra estes dous a rede é o PR_SET_PDEATHSIG com SIGKILL.
  CHECK_FALSE(nu::signal_amarrado(SIGKILL));
  CHECK_FALSE(nu::signal_amarrado(SIGSTOP));
  // E signal que não mata pela acção padrão tambem não entra: o do tamanho da
  // janella chega a cada arrasto de borda, e amarrál-o seria matar a lousa por
  // se redimensionar o terminal.
  CHECK_FALSE(nu::signal_amarrado(SIGWINCH));
  CHECK_FALSE(nu::signal_amarrado(0));
}

TEST_CASE("a lista não traz repetido, que sigaction de repetido perde o de antes") {
  std::vector<int> quaes = nu::signaes_da_lousa();
  std::sort(quaes.begin(), quaes.end());
  CHECK(std::unique(quaes.begin(), quaes.end()) == quaes.end());
}

//   Da lavra do eminente Doutor BURAGA KYO., buraga-kyo ✒
// ══════════════════════════════════════════════════════════════════════════

TEST_CASE("capas pequenas usam escala proporcional para ocupar a area reservada") {
  CHECK(nu::ordem_de_por("capa", "/tmp/pequena.jpg", 4, 2, 20, 10)
            .find("\"scaler\":\"fit_contain\"") != std::string::npos);
  CHECK(nu::ordem_de_por("miniatura_lista_0", "/tmp/pequena.jpg", 0, 0, 6, 3)
            .find("\"scaler\":\"fit_contain\"") != std::string::npos);
  CHECK(nu::ordem_de_por("letra", "/tmp/verso.png", 0, 0, 20, 3)
            .find("\"scaler\"") == std::string::npos);
}
