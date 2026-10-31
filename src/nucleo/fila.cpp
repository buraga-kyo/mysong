// ══════════════════════════════════════════════════════════════════════════
//   TRACTADO DA FILA, LAVRA, src/nucleo/fila.cpp
// ══════════════════════════════════════════════════════════════════════════
// Cumpre o que o cabecalho promette. Nada aqui abre arquivo, nada aqui fala
// com o mpv, e nada aqui ergue excepção.
//
// DOMÍNIO ......... o proprio estado da fila, e cadeias que o cliente entrega.
// CONTRA-DOMÍNIO .. faixa corrente, contagens e respostas booleanas.
// INVARIANTE ...... indice_ menor que faixas_.size(), ou faixas_ vazia. Toda
//                   funcção que move o indice verifica a borda ANTES de mover,
//                   de sorte que a invariante nunca se quebra nem por um
//                   instante intermediario.
// Q.E.D. .......... sendo tudo arithmetica de indice sobre um vector, a prova
//                   não pede placa de som, nem disco, nem rede, e corre em
//                   machina surda no tempo de um piscar.
// ══════════════════════════════════════════════════════════════════════════
#include "nucleo/fila.hpp"

#include <algorithm>
#include <utility>

namespace mysong::nucleo {

bool estado_da_fila_valido(const EstadoDaFila& estado) {
  const auto quantidade_de_faixas = estado.faixas.size();
  if (estado.repeticao != Repeticao::Nenhuma && estado.repeticao != Repeticao::Uma &&
      estado.repeticao != Repeticao::Todas) return false;
  for (const auto& caminho : estado.faixas)
    if (caminho.empty() || caminho.find('\0') != std::string::npos) return false;
  if (quantidade_de_faixas == 0)
    return estado.indice == 0 && estado.ordem.empty() && estado.prioridades.empty() && !estado.origem;
  if (estado.indice >= quantidade_de_faixas ||
      (estado.origem && *estado.origem >= quantidade_de_faixas)) return false;
  std::vector<bool> assentos_vistos(quantidade_de_faixas, false);
  if (estado.embaralhado) {
    if (estado.ordem.size() != quantidade_de_faixas) return false;
    for (const auto indice_da_faixa : estado.ordem) {
      if (indice_da_faixa >= quantidade_de_faixas || assentos_vistos[indice_da_faixa]) return false;
      assentos_vistos[indice_da_faixa] = true;
    }
  } else if (!estado.ordem.empty()) return false;
  std::fill(assentos_vistos.begin(), assentos_vistos.end(), false);
  for (const auto indice_da_faixa : estado.prioridades) {
    if (indice_da_faixa >= quantidade_de_faixas || assentos_vistos[indice_da_faixa]) return false;
    assentos_vistos[indice_da_faixa] = true;
  }
  return true;
}
EstadoDaFila Fila::estado() const {
  return {faixas_, indice_, embaralhado_, repeticao_, ordem_,
          {prioridades_.begin(), prioridades_.end()}, origem_do_percurso_};
}
bool Fila::restaura(EstadoDaFila estado) {
  if (!estado_da_fila_valido(estado)) return false;
  // A deque pode alocar. Prepara-se antes de tocar no estado antigo, para que
  // falta de memoria tambem não deixe metade do percurso assentada.
  std::deque<std::size_t> prioridades(estado.prioridades.begin(), estado.prioridades.end());
  faixas_ = std::move(estado.faixas);
  indice_ = estado.indice;
  embaralhado_ = estado.embaralhado;
  repeticao_ = estado.repeticao;
  ordem_ = std::move(estado.ordem);
  prioridades_ = std::move(prioridades);
  origem_do_percurso_ = estado.origem;
  passo_ = 0;
  sincroniza_passo();
  // Revisões pertencem á corrida actual; numero guardado em disco não serve
  // de autorização para editar uma fila restaurada n'outro processo.
  ++revisao_das_prioridades_;
  return true;
}

void Fila::muda_caminho(std::string_view anterior, const std::string& novo) {
  for (auto& caminho : faixas_)
    if (caminho == anterior) caminho = novo;
}


void Fila::junta(std::string caminho) {
  faixas_.push_back(std::move(caminho));
  // Embaralhado, a faixa nova entra no FIM da permutação, e a permutação NÃO se
  // re-sorteia: a issue proscreve o re-sorteio, e encaixá-la n'um logar sorteado
  // da cauda faria a ordem deixar de se poder inspeccionar. Ella toca por ultimo
  // n'esta passagem; quem a quiser sorteada desliga e torna a ligar o modo.
  if (embaralhado_) ordem_.push_back(faixas_.size() - 1);
}

bool Fila::vazia() const noexcept {
  return faixas_.empty();
}

std::size_t Fila::tamanho() const noexcept {
  return faixas_.size();
}

std::size_t Fila::indice() const noexcept { return indice_; }

// Cadeia vazia em fila vazia: estado legitimo, retracto fiel, e não anomalia.
std::string_view Fila::corrente() const noexcept {
  if (faixas_.empty()) return {};
  return faixas_[indice_];
}

// Os tres passos. Cada um verifica a borda ANTES de mover o indice, e por isso
// a invariante nunca se quebra, nem num instante intermediario.
//
// O passo manual não obedece a «uma». O tocador repete a faixa somente ao
// consumir o fim natural, sem mover esta fila.
//
// Embaralhado, anda-se pelo PASSO da permutação, e o indice vem d'ella. Na
// ponta, «todas» torna ao principio da MESMA permutação: ella não se
// re-sorteia, e a segunda volta corre a ordem da primeira.
bool Fila::avanca_no_percurso() noexcept {
  if (faixas_.empty()) return false;
  if (embaralhado_ && !ordem_.empty()) {
    if (passo_ + 1 < ordem_.size()) ++passo_;
    else if (repeticao_ == Repeticao::Todas) passo_ = 0;
    else return false;
    indice_ = ordem_[passo_];
    return true;
  }
  if (indice_ + 1 < faixas_.size()) { ++indice_; return true; }
  if (repeticao_ != Repeticao::Todas) return false;
  indice_ = 0;
  return true;
}

// O desvio não consome o percurso do album. Passo e indice correntes ainda
// descrevem a faixa que toca; a origem guardada é o ponto de onde retomaremos.
bool Fila::avanca(bool fim_natural) noexcept {
  if (!prioridades_.empty()) {
    if (!origem_do_percurso_) origem_do_percurso_ = indice_;
    indice_ = prioridades_.front();
    prioridades_.pop_front();
    ++revisao_das_prioridades_;
    sincroniza_passo();
    return true;
  }
  if (origem_do_percurso_) {
    const auto indice_da_prioridade = indice_;
    indice_ = *origem_do_percurso_;
    sincroniza_passo();
    if ((fim_natural && repeticao_ == Repeticao::Uma) || avanca_no_percurso()) {
      origem_do_percurso_.reset();
      ++revisao_das_prioridades_;
      return true;
    }
    // Não ha sucessora: mantém a ultima prioridade como faixa corrente. Mostrar
    // a origem como se tivesse tocado mentiria sobre o ultimo som que se ouviu.
    indice_ = indice_da_prioridade;
    sincroniza_passo();
    return false;
  }
  if (fim_natural && repeticao_ == Repeticao::Uma && !vazia()) return true;
  return avanca_no_percurso();
}
bool Fila::proxima() noexcept { return avanca(false); }
bool Fila::avanca_apos_fim() noexcept { return avanca(true); }

void Fila::sincroniza_passo() noexcept {
  if (!embaralhado_) return;
  const auto encontrado = std::find(ordem_.begin(), ordem_.end(), indice_);
  if (encontrado != ordem_.end()) passo_ = static_cast<std::size_t>(encontrado - ordem_.begin());
}
bool Fila::poe_na_prioridade(std::size_t indice_da_faixa) {
  if (indice_da_faixa >= faixas_.size()) return false;
  if (std::find(prioridades_.begin(), prioridades_.end(), indice_da_faixa) != prioridades_.end())
    return false;
  prioridades_.push_back(indice_da_faixa);
  ++revisao_das_prioridades_;
  return true;
}
bool Fila::retira_da_prioridade(std::size_t indice_do_pedido, std::uint64_t revisao_esperada) {
  if (revisao_esperada != revisao_das_prioridades_ || indice_do_pedido >= prioridades_.size())
    return false;
  prioridades_.erase(prioridades_.begin() + static_cast<std::ptrdiff_t>(indice_do_pedido));
  ++revisao_das_prioridades_;
  return true;
}
bool Fila::limpa_prioridades(std::uint64_t revisao_esperada) {
  if (revisao_esperada != revisao_das_prioridades_) return false;
  if (!prioridades_.empty()) {
    prioridades_.clear();
    ++revisao_das_prioridades_;
  }
  // A prioridade já em curso termina normalmente e conserva sua origem.
  return true;
}

// O passo para traz. «todas» envolve nos DOUS sentidos: no MPRIS este modo
// chama-se Playlist, que é a lista a girar, e girar n'um sentido só faria o `p`
// na primeira faixa recusar debaixo de um modo que promette giro.
//
// «uma» NÃO prende aqui, e é de proposito: a issue nomeou sómente o proxima(),
// e deixar este livre dá ao operador a sahida do laço sem lhe mexer no modo.
bool Fila::anterior() noexcept {
  if (origem_do_percurso_) {
    indice_ = *origem_do_percurso_;
    origem_do_percurso_.reset();
    ++revisao_das_prioridades_;
    sincroniza_passo();
    return true;
  }
  if (faixas_.empty()) return false;
  if (embaralhado_ && !ordem_.empty()) {
    if (passo_ > 0) --passo_;
    else if (repeticao_ == Repeticao::Todas) passo_ = ordem_.size() - 1;
    else return false;
    indice_ = ordem_[passo_];
    return true;
  }
  if (indice_ > 0) { --indice_; return true; }
  if (repeticao_ != Repeticao::Todas) return false;
  indice_ = faixas_.size() - 1;
  return true;
}

// O alvo é SEMPRE o assento na ordem de chegada, embaralhado ou não: é o que o
// socket, o navegador e o trackid do MPRIS já falam, e fazer o mesmo numero
// querer dizer duas cousas conforme o modo quebraria cliente que hoje existe. O
// passo re-synchroniza-se, para que a faixa corrente siga a ser a do passo.
bool Fila::ir_para(std::size_t alvo) noexcept {
  if (alvo >= faixas_.size()) return false;
  indice_ = alvo;
  if (origem_do_percurso_) {
    origem_do_percurso_.reset();
    ++revisao_das_prioridades_;
  }
  sincroniza_passo();
  return true;
}

// A permutação e o passo vão com as faixas; os dous MODOS ficam. São assento do
// operador, e não conteudo da fila: esvaziar não é desligar o embaralhar.
void Fila::reinicia_percurso() noexcept {
  if (origem_do_percurso_ || !embaralhado_ || ordem_.empty()) return;
  const auto corrente = std::find(ordem_.begin(), ordem_.end(), indice_);
  if (corrente == ordem_.end()) return;
  std::rotate(ordem_.begin(), corrente, ordem_.end());
  passo_ = 0;
}

void Fila::esvazia() noexcept {
  if (!prioridades_.empty() || origem_do_percurso_) ++revisao_das_prioridades_;
  prioridades_.clear();
  origem_do_percurso_.reset();
  faixas_.clear();
  indice_ = 0;
  ordem_.clear();
  passo_ = 0;
}

const std::vector<std::string>& Fila::todas() const noexcept { return faixas_; }

// O EMBARALHAR. Ligar sorteia UMA ordem de toda a fila; desligar deita-a fóra. Nem
// uma cousa nem outra toca no indice_, que segue a FAIXA e não a posição: é por
// isso que desligar não troca a faixa que está a tocar.
//
// A faixa corrente vae ao PRINCIPIO da permutação, e não ao logar que o sorteio
// lhe desse. É a unica lavra que honra ao mesmo tempo as duas cousas que a issue
// pede: «a faixa corrente NÃO troca» e «nenhuma faixa torna antes de todas terem
// tocado». Cahindo ella no meio, as que ficassem atraz nunca tocariam n'aquella
// passagem, e a permutação não esgotaria.
void Fila::embaralhar(bool ligado) {
  // LIGAR o que já está ligado não é sortear de novo: é nada. Sem esta guarda,
  // um «playerctl shuffle on» com o modo já ligado, que todo cliente do MPRIS
  // tem por inocuo, deitaria a permutação fóra, sortearia outra, e faria tornar
  // faixa que já tocou; e é essa a invariante do centro da issue. Desligar e
  // tornar a ligar segue a ser o modo de re-sortear, e é o unico.
  if (embaralhado_ == ligado) return;
  embaralhado_ = ligado;
  ordem_.clear();
  passo_ = 0;
  if (!ligado || faixas_.empty()) return;
  ordem_.reserve(faixas_.size());
  const auto indice_da_origem = origem_do_percurso_.value_or(indice_);
  ordem_.push_back(indice_da_origem);
  for (std::size_t assento = 0; assento < faixas_.size(); ++assento)
    if (assento != indice_da_origem) ordem_.push_back(assento);
  // Sorteia-se a CAUDA, do segundo assento em deante: o primeiro é a faixa que
  // toca, e mexer n'elle seria trocá-la.
  std::shuffle(ordem_.begin() + 1, ordem_.end(), sorteio_);
  sincroniza_passo();
}

bool Fila::embaralhado() const noexcept { return embaralhado_; }

const std::vector<std::size_t>& Fila::ordem() const noexcept { return ordem_; }

// O REPETIR. Punho secco: assenta o modo e mais nada. Não move o indice, não
// toca na permutação, e não manda tocar cousa alguma; quem o lê é o andar da
// fila, logo abaixo. Assim ligar o repetir no meio de uma faixa não a
// interrompe, que é o que o operador espera de um modo.
void Fila::repetir(Repeticao modo) noexcept { repeticao_ = modo; }

Repeticao Fila::repeticao() const noexcept { return repeticao_; }

}  // namespace mysong::nucleo

// ══════════════════════════════════════════════════════════════════════════
//   Da lavra do eminente Doutor BRAGA US, Professor de Sciências Mathemáticas
//   e Geómetra desta Casa. Manuscripto lavrado no Anno da Graça de MDCCCXCVIII.
//, Braga Us ✒
// ══════════════════════════════════════════════════════════════════════════
