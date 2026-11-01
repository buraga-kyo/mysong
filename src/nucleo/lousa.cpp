// ══════════════════════════════════════════════════════════════════════════
//   TRACTADO DA LOUSA, src/nucleo/lousa.cpp
// ══════════════════════════════════════════════════════════════════════════
// A implementação. As puras primeiro; o filho e o cano no fim.
//
// DOMÍNIO ......... o rectangulo em célullas, e o caminho de uma imagem.
// CONTRA-DOMÍNIO .. linhas de JSON, e um filho que morre com o tocador.
// INVARIANTE ...... funcção alguma d'aqui lança nem espera pelo filho.
// Q.E.D. .......... a composição do JSON não conhece o filho, d'onde a prova do
//                   protocolo corre sem X11 vivo.
// ══════════════════════════════════════════════════════════════════════════
#include "nucleo/lousa.hpp"

#include "nucleo/aquisicao.hpp"  // corre(): o fork e o exec sem shell

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdlib>

#include <fcntl.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

namespace mysong::nucleo {

namespace {

// O FILHO d'esta Casa, guardado FÓRA do objecto para que o `atexit` o alcance:
// o handler d'elle não toma argumento algum. Atomico porque a sahida pode vir
// de fio que não é o que ergueu a lousa. UM, e a regra é declarada: uma lousa
// por processo, que duas dariam duas janellas a disputar o mesmo canto.
std::atomic<int> o_filho{-1};

void mata_o_filho() {
  const int quem = o_filho.exchange(-1);
  // SIGKILL, pela razão do PDEATHSIG: esta funcção só corre com o tocador já a
  // morrer, e o ueberzugpp APANHA o SIGTERM. O `exchange` de um atomico sem
  // fechadura é dos poucos que a norma admitte dentro de tratador de signal.
  if (quem > 0) ::kill(quem, SIGKILL);
}

// A REDE DOS SIGNAES, e é a terceira porta. Morrendo o tocador pela acção
// PADRÃO de um signal, o destructor não corre e o `atexit` tambem não: o FTXUI,
// ao receber HUP, INT ou TERM, repõe o tratador de antes e torna a levantar o
// signal (app.cpp, RestoreSignalHandlerAndRaise), e a acção padrão mata sem
// desenrolar cousa alguma. As duas portas da Casa fechavam-se ao mesmo tempo.
//
// E o tratador de antes é JUSTAMENTE este: instalado antes do Loop, elle entra
// na taboa dos «de antes» do FTXUI, e é para elle que o levantar torna. A tela
// já foi devolvida ao terminal quando isto corre.
struct sigaction o_de_antes[NSIG];

void mata_e_repassa(int signal) {
  mata_o_filho();  // um kill() e nada mais: é o que cabe n'um tratador
  if (signal > 0 && signal < NSIG) {
    ::sigaction(signal, &o_de_antes[signal], nullptr);
    ::raise(signal);
  }
}

void amarra_os_signaes() {
  struct sigaction assim;
  assim.sa_handler = mata_e_repassa;
  ::sigemptyset(&assim.sa_mask);
  assim.sa_flags = SA_RESTART;
  for (const int qual : signaes_da_lousa())
    ::sigaction(qual, &assim, &o_de_antes[qual]);
}

void solta_os_signaes() {
  for (const int qual : signaes_da_lousa())
    ::sigaction(qual, &o_de_antes[qual], nullptr);
}

// ergue, o fork com CANO na entrada do filho: devolve o pid, e menos um
// quando não vae. SOCKETPAR, e não `pipe`: escrevendo-se n'um cano cujo leitor
// morreu, o systema manda SIGPIPE e o padrão d'elle mata o processo; com o
// socket, o MSG_NOSIGNAL desliga isso SEM tocar no tratador global.
//
// E CLOEXEC, pelo precedente dos tres soquetes do `api/socket.cpp`: sem elle o
// cano escapava para todo filho que a obra erguesse depois (o `yt-dlp` da
// baixa, o mpv do video), e morrendo o tocador durante uma baixa o Überzug++
// não via o fim do cano, que o outro filho ainda o segurava. O pedido de sahir
// em ORDEM deixava de valer, e sobrava sómente o PR_SET_PDEATHSIG.
int ergue(int* cano) noexcept {
  // O ARGV ergue-se ANTES do fork, e não dentro do filho. Depois do fork o
  // filho tem UM fio, e ali sómente é legitimo o que serve a tratador de
  // signal; alocar não serve. Quando esta lousa nasce, a libmpv já ergueu os
  // fios d'ella: um d'elles pode estar dentro do `malloc`, com a fechadura da
  // arena na mão, no instante do fork, e o filho herdaria essa fechadura
  // tomada por fio que ali não existe, e travava para sempre a segurar a ponta
  // do cano. A memoria vem COPIADA, d'onde os `c_str()` valem no filho.
  const std::vector<std::string> ordem = argumentos_da_lousa();
  std::vector<char*> argv;
  argv.reserve(ordem.size() + 1);
  for (const std::string& um : ordem)
    argv.push_back(const_cast<char*>(um.c_str()));
  argv.push_back(nullptr);
  int par[2] = {-1, -1};
  if (::socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, par) != 0) return -1;
  const ::pid_t filho = ::fork();
  if (filho < 0) { ::close(par[0]); ::close(par[1]); return -1; }
  if (filho == 0) {
    ::close(par[0]);  // senão a entrada d'elle nunca veria o fim do cano
    ::dup2(par[1], STDIN_FILENO);
    // Sahida e erro ao buraco: byte do filho no terminal estraga o quadro.
    const int buraco = ::open("/dev/null", O_WRONLY);
    if (buraco >= 0) {
      ::dup2(buraco, STDOUT_FILENO);
      ::dup2(buraco, STDERR_FILENO);
      ::close(buraco);
    }
    // O CLOEXEC do par não estorva o filho: o `dup2` limpa-o no descriptor
    // novo. E o fecho guarda-se contra `par[1]` valer zero, que ahi elle
    // fecharia a entrada que se acabou de armar.
    if (par[1] != STDIN_FILENO) ::close(par[1]);
    // A MORTE PROMETTIDA, e agora com SIGKILL. Era SIGTERM, e SIGTERM não
    // bastava: MEDIDO em 03/09 no /proc d'elle, o ueberzugpp APANHA o SIGHUP,
    // o SIGINT e o SIGTERM (SigCgt 0x100004003), e signal apanhavel é PEDIDO e
    // não garantia. Parado ou preso, elle guarda-o pendente (ShdPnd 0x4001) e
    // vive, reparentado ao gestor da sessão: é o orphão que a irmã viu vinte e
    // quatro vezes. O SIGKILL alcança o mesmo processo parado, e é a unica
    // porta que o kernel fecha sem pedir licença a ninguem.
    ::prctl(PR_SET_PDEATHSIG, SIGKILL);
    // O limite d'esta guarda fica dito: em sessão com sub-reaper (o gestor do
    // utilizador é um), o orphão vae parar a elle e não ao pid um, d'onde ella
    // cala-se. Falha ABERTA, e a corrida que cobre é de microsegundos.
    if (::getppid() == 1) ::_exit(0);
    ::execvp(argv[0], argv.data());
    ::_exit(127);  // o 127 do shell para «commando não achado»
  }
  ::close(par[1]);
  // NÃO BLOQUEANTE: cano cheio não ha de segurar o quadro do pintor.
  const int bandeiras = ::fcntl(par[0], F_GETFL, 0);
  if (bandeiras >= 0) ::fcntl(par[0], F_SETFL, bandeiras | O_NONBLOCK);
  *cano = par[0];
  return static_cast<int>(filho);
}

}  // namespace

EscoadouroDaLousa::EscoadouroDaLousa(Escrevedor escrevedor)
    : escrevedor_(std::move(escrevedor)) {}

bool EscoadouroDaLousa::escolhe_linha() {
  for (const auto& [identidade, desejada] : desejadas_) {
    const auto entregue = entregues_.find(identidade);
    const bool egual = entregue != entregues_.end() &&
                       entregue->second.posta == desejada.posta &&
                       entregue->second.ordem == desejada.ordem;
    const bool ausente = !desejada.posta && entregue == entregues_.end();
    if (!egual && !ausente) {
      linha_ = Linha{identidade, desejada, 0};
      return true;
    }
  }
  if (comando_final_) {
    linha_ = Linha{{}, {std::move(*comando_final_),false},0,true};
    comando_final_.reset();
    return true;
  }
  return false;
}

bool EscoadouroDaLousa::deseja(std::string identidade, std::string ordem,
                               bool posta) noexcept {
  try {
    const Intencao nova{std::move(ordem), posta};
    const auto antiga = desejadas_.find(identidade);
    const auto entregue = entregues_.find(identidade);
    // Só vontade ainda não entregue conta como substituição; movimento normal não.
    const bool por_comecar = antiga != desejadas_.end() &&
        (entregue == entregues_.end() || entregue->second.ordem != antiga->second.ordem) &&
        !(linha_ && linha_->identidade == identidade && linha_->deslocamento > 0);
    if (por_comecar &&
        (antiga->second.posta != nova.posta ||
         antiga->second.ordem != nova.ordem))
      ++substituidas_;
    desejadas_[identidade] = nova;
    if (linha_ && linha_->identidade == identidade &&
        linha_->deslocamento == 0 &&
        (linha_->intencao.posta != nova.posta ||
         linha_->intencao.ordem != nova.ordem))
      linha_.reset();
    return drena();
  } catch (...) {
    falhou_ = true;
    ++falhas_;
    return false;
  }
}

bool EscoadouroDaLousa::drena() noexcept {
  if (falhou_) return false;
  try {
    while (linha_ || escolhe_linha()) {
      std::string_view restante(linha_->intencao.ordem);
      restante.remove_prefix(linha_->deslocamento);
      errno = 0;
      const ssize_t postos = escrevedor_(restante);
      if (postos < 0 && errno == EINTR) return false;
      if (postos < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) return false;
      if (postos <= 0 || static_cast<std::size_t>(postos) > restante.size()) {
        falhou_ = true;
        ++falhas_;
        return false;
      }
      linha_->deslocamento += static_cast<std::size_t>(postos);
      if (linha_->deslocamento != linha_->intencao.ordem.size()) continue;
      if (!linha_->avulsa) {
        if (linha_->intencao.posta) entregues_[linha_->identidade] = linha_->intencao;
        else entregues_.erase(linha_->identidade);
      }
      ++concluidas_;
      linha_.reset();
    }
    return true;
  } catch (...) {
    falhou_ = true;
    ++falhas_;
    return false;
  }
}

bool EscoadouroDaLousa::apos_imagens(std::string comando) noexcept {
  try { comando_final_ = std::move(comando); return drena(); }
  catch (...) { falhou_ = true; ++falhas_; return false; }
}

bool EscoadouroDaLousa::pendente() const noexcept {
  if (falhou_) return false;
  if (linha_ || comando_final_) return true;
  for (const auto& [identidade, desejada] : desejadas_) {
    const auto entregue = entregues_.find(identidade);
    if (!desejada.posta && entregue == entregues_.end()) continue;
    if (entregue == entregues_.end() ||
        entregue->second.posta != desejada.posta ||
        entregue->second.ordem != desejada.ordem)
      return true;
  }
  return false;
}

Lousa::Lousa(ModoDaLousa modo) noexcept
    // Desligada, NÃO se pergunta ao mundo: os argumentos de uma chamada
    // avaliam-se todos, e o `versao_da_lousa` ergue processo. Quem escreveu
    // `lousa = nao` não ha de pagar um fork por isso ao abrir o tocador.
    : parecer_(modo == ModoDaLousa::Nao
                   ? parecer_da_lousa(modo, false, false)
                   : parecer_da_lousa(modo, ha_display(),
                                      !versao_da_lousa().empty())),
      escoadouro_([this](std::string_view bytes) -> ssize_t {
        if (!disponivel()) return 0;
        return ::send(cano_, bytes.data(), bytes.size(), MSG_NOSIGNAL);
      }) {
  if (!parecer_.de_pe) return;
  filho_ = ergue(&cano_);
  if (filho_ < 0) {
    parecer_ = {false, "o ueberzugpp não se ergueu"};
    return;
  }
  vivo_ = true;
  ++geracao_do_processo_;
  recuperavel_ = true;
  // O PRIMEIRO fica: `store` deixaria uma segunda lousa roubar a rede do
  // atexit da primeira. A regra é uma por processo, e o punho não a impõe.
  int nenhum = -1;
  o_filho.compare_exchange_strong(nenhum, filho_);
  // UMA vez por processo: o atexit não desregista, e registar por objecto
  // encheria a taboa d'elle na bateria que erguesse muitas lousas.
  static const bool registado = std::atexit(mata_o_filho) == 0;
  (void)registado;
  amarra_os_signaes();
}

Lousa::~Lousa() noexcept {
  // Solta-se ANTES de matar: o tratador já não tem filho que valha, e deixál-o
  // posto faria a lousa seguinte achar a rede d'esta na taboa dos «de antes».
  if (recuperavel_) solta_os_signaes();
  tira_tudo();
  // O fim do cano é o pedido de sahir em ordem; o SIGTERM vem depois, para o
  // caso de elle estar preso a redimensionar uma imagem grande.
  if (cano_ >= 0) ::close(cano_);
  if (filho_ > 0) {
    o_filho.store(-1);
    ::kill(filho_, SIGTERM);
    // A UNICA espera d'este modulo, e é da SAHIDA: sem ella o filho ficaria
    // zombie e a janella d'elle podia sobreviver ao ultimo quadro do tocador,
    // que é justamente o fantasma que a issue manda não deixar na tela.
    //
    // Mas espera-se com TECTO, que o tractado promette que nada bloqueia:
    // cahindo o servidor de X, o Überzug++ pode ficar preso n'uma chamada que
    // não volta e não tratar o SIGTERM, e o tocador ficava pendurado sem
    // quadro nenhum a pedir um kill de fóra. Duzentos milesimos, e depois o
    // SIGKILL, contra o qual ninguem resiste: o waitpid que vem a seguir a
    // elle já tem tecto de facto.
    int estado = 0;
    for (int volta = 0; volta < 40; ++volta) {
      if (::waitpid(filho_, &estado, WNOHANG) == filho_) return;
      ::usleep(5000);
    }
    ::kill(filho_, SIGKILL);
    while (::waitpid(filho_, &estado, 0) < 0 && errno == EINTR) {}
  }
}

bool Lousa::recupera() noexcept {
  if (!recuperavel_) return false;
  if (filho_ > 0) {
    int estado = 0;
    const pid_t resultado = ::waitpid(filho_, &estado, WNOHANG);
    if (resultado == 0) {
      if (!vivo_) ::kill(filho_, SIGKILL);
      return vivo_;
    }
    if (resultado < 0 && errno != ECHILD) return vivo_;
    o_filho.store(-1);
    filho_ = -1; vivo_ = false;
    if (cano_ >= 0) ::close(cano_);
    cano_ = -1;
  }
  const auto agora = std::chrono::steady_clock::now();
  if (agora < proxima_tentativa_) return false;
  proxima_tentativa_ = agora + std::chrono::seconds(2);
  filho_ = ergue(&cano_);
  if (filho_ < 0) return false;
  o_filho.store(filho_);
  vivo_ = true;
  ++geracao_do_processo_;
  escoadouro_.reinicia();
  return true;
}

bool Lousa::disponivel() const noexcept { return vivo_ && cano_ >= 0; }

bool Lousa::poe(std::string_view identidade, const std::filesystem::path& imagem,
                int collunha, int linha, std::size_t largura,
                std::size_t altura) noexcept {
  if (!disponivel() || imagem.empty() || largura == 0 || altura == 0)
    return false;
  identidades_.insert(std::string(identidade));
  const bool inteira = escoadouro_.deseja(
      std::string(identidade),
      ordem_de_por(identidade, imagem, collunha, linha, largura, altura), true);
  if (escoadouro_.falhou()) drena();
  return inteira;
}

bool Lousa::tira(std::string_view identidade) noexcept {
  const bool inteira = escoadouro_.deseja(std::string(identidade),
                                          ordem_de_tirar(identidade), false);
  if (inteira) identidades_.erase(std::string(identidade));
  if (escoadouro_.falhou()) drena();
  return inteira;
}

bool Lousa::reexibe() noexcept {
  const char* painel = std::getenv("TMUX_PANE");
  if (!disponivel() || painel == nullptr || *painel == '\0') return false;
  const bool inteira = escoadouro_.apos_imagens(
      "{\"action\":\"tmux\",\"hook\":\"session-window-changed\"}\n");
  if (escoadouro_.falhou()) drena();
  return inteira;
}

bool Lousa::drena() noexcept {
  const bool inteira = escoadouro_.drena();
  if (escoadouro_.falhou()) {
    vivo_ = false;
    if (filho_ > 0) ::kill(filho_, SIGTERM);
  }
  return inteira;
}

void Lousa::empurra(const std::filesystem::path& imagem) noexcept {
  if (!disponivel() || imagem.empty()) return;
  empurrao_ = !empurrao_;
  // Mil e quinhentas célullas á esquerda: terminal algum está a tanto do canto,
  // d'onde a janella cae inteira fóra da tela e ninguem a vê. Não entra nas
  // `postas_` de proposito: não ha o que tirar de janella que se não vê, e o
  // filho leva-a comsigo ao morrer.
  escoadouro_.deseja(
      "empurrao",
      ordem_de_por("empurrao", imagem,
                   empurrao_ ? COLLUNHA_DO_EMPURRAO
                             : COLLUNHA_DO_EMPURRAO - 1,
                   0, LARGURA_DO_EMPURRAO, ALTURA_DO_EMPURRAO),
      true);
  if (escoadouro_.falhou()) drena();
}

void Lousa::tira_tudo() noexcept {
  // As chaves copiam-se ANTES: o tira() muta a taboa, e apagar dentro do laço
  // que a percorre invalidaria o proprio percurso.
  const std::vector<std::string> quaes(identidades_.begin(), identidades_.end());
  for (const std::string& qual : quaes) tira(qual);
}

std::vector<std::string> argumentos_da_lousa() {
  return {"ueberzugpp", "layer", "--silent", "-o", "x11"};
}

std::string escapado_em_json(std::string_view texto) {
  std::string sahida;
  for (const char letra : texto) {
    const auto octeto = static_cast<unsigned char>(letra);
    if (letra == '"' || letra == '\\') {
      sahida += '\\';
      sahida += letra;
    } else if (octeto < 0x20) {
      // Os de controle vão TODOS na fórma longa: uma só cobre os trinta e
      // dous, e caminho com um d'elles dentro não merece taboa á parte.
      static const char kAlgarismos[] = "0123456789abcdef";
      sahida += "\\u00";
      sahida += kAlgarismos[octeto >> 4];
      sahida += kAlgarismos[octeto & 0x0F];
    } else {
      sahida += letra;
    }
  }
  return sahida;
}

std::string ordem_de_por(std::string_view identidade,
                         const std::filesystem::path& imagem, int collunha,
                         int linha, std::size_t largura, std::size_t altura) {
  return "{\"action\":\"add\",\"identifier\":\"" + escapado_em_json(identidade) +
         "\",\"x\":" + std::to_string(collunha) +
         ",\"y\":" + std::to_string(linha) +
         ",\"max_width\":" + std::to_string(largura) +
         ",\"max_height\":" + std::to_string(altura) + ",\"path\":\"" +
         escapado_em_json(imagem.string()) + "\"" +
         ((identidade == "capa" || identidade.find("miniatura_lista_") == 0)
              ? ",\"scaler\":\"fit_contain\"" : "") + "}\n";
}

std::string ordem_de_tirar(std::string_view identidade) {
  return "{\"action\":\"remove\",\"identifier\":\"" +
         escapado_em_json(identidade) + "\"}\n";
}

OrdemDaCapa ordem_da_capa(bool lousa_de_pe, bool /*foco_dentro*/, bool ha_arquivo,
                          bool caixa_pintada) noexcept {
  /*
   * Nobre e sagaz leitor, outrora a lógica que governava a exibição de nossa bela 
   * capa fotográfica estava submetida a uma restrição demasiadamente espartana: 
   * exigia-se a presença irrestrita do foco de atenção do operador (foco_dentro).
   * Todavia, tal rigor acarretava um dano estético insuportável, transmutando a 
   * nítida gravura em um mosaico rústico (pixelado) sempre que os olhos da 
   * máquina se desviavam. 
   * Para assegurar que a obra permaneça sempre nítida e formosa, alheia às 
   * distrações periféricas, a condição atrelada ao foco foi deliberadamente omitida.
   */
  return lousa_de_pe && ha_arquivo && caixa_pintada
             ? OrdemDaCapa::Poe
             : OrdemDaCapa::Tira;
}

// lados_do_empurrao, a reducção do Überzug++ em duas linhas: cabe por dentro,
// proporção guardada. Escripta aqui, e não sómente confiada, porque é d'ella
// que se prova que lado algum chega a zero.
Medida lados_do_empurrao(Medida imagem, Medida cellula) noexcept {
  if (imagem.largura == 0 || imagem.altura == 0) return {};
  const std::size_t caixa_larga = LARGURA_DO_EMPURRAO * cellula.largura;
  const std::size_t caixa_alta = ALTURA_DO_EMPURRAO * cellula.altura;
  // Manda o lado que aperta primeiro, que é o da MENOR razão de reducção.
  return caixa_larga * imagem.altura <= caixa_alta * imagem.largura
             ? Medida{caixa_larga, caixa_larga * imagem.altura / imagem.largura}
             : Medida{caixa_alta * imagem.largura / imagem.altura, caixa_alta};
}

Parecer parecer_da_lousa(ModoDaLousa modo, bool ha_display, bool ha_programa) {
  if (modo == ModoDaLousa::Nao)
    return {false, "desligada pelo ajuste: lousa = nao"};
  // A falta do PROGRAMA vem antes da do DISPLAY, e não é ordem gratuita: quem
  // não o installou ha de ler o remedio, e não «sem DISPLAY», que o mandaria
  // caçar defeito no servidor graphico por causa de um apt que falta.
  if (!ha_programa) return {false, "falta o ueberzugpp; ficam os symbolos"};
  if (!ha_display && modo != ModoDaLousa::Sim)
    return {false, "sem DISPLAY; a janella d'ella é de X11"};
  return {true, "X11"};
}

bool ha_display() {
  const char* const tela = std::getenv("DISPLAY");
  return tela != nullptr && tela[0] != '\0';
}

std::string versao_da_lousa() {
  // UMA chamada responde ás duas perguntas do diagnostico: se o programa está,
  // e qual é. Perguntar ao PATH á mão daria a primeira e não a segunda, e o
  // --sonda ha de dizer a versão, que é o que muda o protocolo por baixo de nós.
  std::string colhido;
  if (corre({"ueberzugpp", "--version"}, &colhido) != 0) return {};
  const std::size_t fim = colhido.find('\n');
  if (fim != std::string::npos) colhido.resize(fim);
  while (!colhido.empty() && colhido.back() == '\r') colhido.pop_back();
  return colhido;
}

const std::vector<int>& signaes_da_lousa() {
  static const std::vector<int> kQuaes = {SIGHUP, SIGINT, SIGQUIT, SIGTERM};
  return kQuaes;
}

bool signal_amarrado(int signal) noexcept {
  const std::vector<int>& quaes = signaes_da_lousa();
  return std::find(quaes.begin(), quaes.end(), signal) != quaes.end();
}

std::string texto_da_lousa(const Parecer& parecer, std::string_view versao) {
  std::string texto = "\n  lousa: ";
  if (!parecer.de_pe) return texto + parecer.razao + "\n";
  // A versão vae CRUA como o programa a deu («ueberzugpp 2.9.8»): recortar-lhe
  // o nome para o tornar a escrever seria duas verdades a divergirem no dia em
  // que elle mudar a linha.
  texto += versao.empty() ? "ueberzugpp" : std::string(versao);
  return texto + ", " + parecer.razao + "\n";
}

}  // namespace mysong::nucleo

//   Da lavra do eminente Doutor BURAGA KYO., buraga-kyo ✒
// ══════════════════════════════════════════════════════════════════════════
