// ══════════════════════════════════════════════════════════════════════════
//   TRACTADO DO TOCADOR, src/nucleo/tocador.hpp
// ══════════════════════════════════════════════════════════════════════════
// Casa a potencia com a ordem: toma um Motor emprestado e uma Fila propria, e
// traduz «proxima» em «tocar a faixa que vem depois». É aqui que o estado se
// guarda e que o pregão se faz; o motor não sabe de fila, e a fila não sabe de
// som.
//
// DOMÍNIO ......... um Motor, qualquer que seja a sua carne, e ordens de
//                   operador: tocar, proxima, anterior, pausar, retomar,
//                   buscar, volume, mudo.
// CONTRA-DOMÍNIO .. booleano a cada ordem, o estado, e o pregão aos ouvintes.
// INVARIANTE ...... o tocador guarda REFERENCIA ao motor, e não a sua
//                   propriedade: quem o construiu ha de manter o motor vivo
//                   mais tempo que o tocador. Todo evento sahe DEPOIS de o
//                   estado interno já ter mudado, de sorte que o ouvinte nunca
//                   vê um retracto que já não vale.
// Q.E.D. .......... sendo o Motor abstracto, esta classe inteira se prova com
//                   um dublê em machina surda; e sendo o ouvinte um functor
//                   que se registra, o tocador emitte sem conhecer quem ouve.
// ══════════════════════════════════════════════════════════════════════════
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "nucleo/analisador.hpp"
#include "nucleo/fila.hpp"
#include "nucleo/motor.hpp"

namespace mysong::nucleo {

// O RETRACTO: o instante inteiro do tocador, colhido debaixo de UMA tomada da
// tranca. Quem pergunta campo a campo colhe cada campo de um momento; quem
// arma tela, pregão de barramento ou assignatura quer o MESMO momento, e é
// para esses que o retracto existe. A faixa vae COPIADA: vista crua da fila
// não atravessa a tranca.
struct Retracto {
  Estado estado = Estado::Parado;
  std::shared_ptr<const std::string> faixa;      // vazia quando nenhuma faixa está em curso
  double posicao = 0.0;   // em segundos, contados do inicio da faixa
  double duracao = 0.0;
  int volume = 100;
  // O MUDO (issue #106) não é volume zero: é o volume GUARDADO com o motor
  // calado. Quem pinta a fita precisa de os distinguir, que zero por escolha
  // do operador mostra o numero e mudo mostra a palavra.
  bool mudo = false;
  bool audio_separado = false;
  std::size_t indice = 0;  // 0 tambem em fila vazia: pergunte-se ao tamanho
  std::size_t tamanho = 0;
  bool embaralhado = false;
  Repeticao repeticao = Repeticao::Nenhuma;
  std::uint64_t reproducao = 0;
  std::uint64_t revisao_das_prioridades = 0;
  std::size_t prioridades_pendentes = 0;
  bool tocando_prioridade = false;
};

// A lista de caminhos e a revisão são do MESMO instante. Quem retira um pedido
// precisa devolver esta revisão; se a musica avançou, recusa-se em vez de tirar
// outro pedido que herdou a posição. A faixa já em curso não entra nos pendentes.
struct RetractoDasPrioridades {
  std::vector<std::string> caminhos;
  std::uint64_t revisao = 0;
  bool tocando_prioridade = false;
};

// Dez annos de segundos é mais que uma gravação usual e cabe nas contas da
// tela. O limite é do estado persistido: lixo numerico não vira conversão
// fóra de faixa em minutos, pixels ou indices depois da leitura do arquivo.
inline constexpr double SEGUNDOS_DA_SESSAO_NO_MAXIMO = 10.0 * 365 * 24 * 60 * 60;
struct EstadoDaSessao {
  EstadoDaFila fila;
  double posicao = 0;
  double duracao = 0;
};
bool estado_da_sessao_valido(const EstadoDaSessao& estado);

class Tocador {
 public:
  explicit Tocador(Motor& motor) noexcept;
  EstadoDaSessao sessao() const;
  // Arranque silencioso: só acceita tocador vazio e parado. A restauração
  // prepara a eleição pausada e não chama tocar no motor. Retomar carregará.
  bool restaura_sessao(EstadoDaSessao estado);

  Tocador(const Tocador&) = delete;
  Tocador& operator=(const Tocador&) = delete;

  // A fila é do tocador, e arma-se por estes punhos TRANCADOS. A referencia
  // crua sahiu na issue #50: vista que atravessa a tranca ninguem guarda.
  // Juntar devolve o tamanho novo, para que «juntei e é o ultimo» não vire
  // duas perguntas com o mundo andando no meio. Nada d'isto desce ao motor:
  // tocar é ordem á parte, como sempre foi.
  std::size_t junta(std::string caminho);
  void muda_caminho(std::string_view anterior, const std::string& novo);
  bool ir_para(std::size_t alvo);
  // O `indice` opcional sahe da MESMA tomada da tranca que as faixas: quem
  // lista para armar tela quer o assento do MESMO momento, e duas tomadas dão
  // indice que pode apontar fóra da lista que sahiu. É a razão do Retracto
  // acima, applicada á fila.
  std::vector<std::string> faixas(std::size_t* indice = nullptr) const;

  // ── OS DOUS MODOS (issue #62). Alternar e ciclar são punhos PROPRIOS, e não
  // «ler de fóra e depois escrever»: entre a leitura e a escripta caberia outro
  // fio, e o socket, o barramento e a tecla batem no MESMO tocador.
  void embaralhar(bool ligado);
  bool alterna_embaralhar();
  void repetir(Repeticao modo);
  Repeticao cicla_repetir();

  // Manda tocar a faixa corrente da fila. Falso em fila vazia.
  bool tocar_corrente();

  // Elege um caminho sem duplicá-lo e toca-o numa única tomada da tranca.
  bool tocar(const std::string& caminho);
  bool tocar_lista(const std::vector<std::string>& faixas, std::size_t eleito);

  // Andam pela fila e mandam tocar a faixa nova. Falso na borda, e ahi NADA se
  // manda ao motor: a faixa que tocava continua a tocar.
  bool proxima();
  bool tocar_a_seguir(const std::string& caminho_da_faixa);
  RetractoDasPrioridades prioridades() const;
  bool retirar_da_prioridade(std::size_t indice_do_pedido, std::uint64_t revisao_esperada);
  bool limpar_prioridades(std::uint64_t revisao_esperada);
  bool anterior();

  bool pausar();
  bool retomar();
  bool buscar(double segundos);
  bool volume(int porcento);
  bool equalizar(const GanhosDoEqualizador& ganhos);
  GanhosDoEqualizador equalizacao() const;

  // ── O MUDO (issue #106). Alternar de UMA tomada, como os dous modos: o
  // volume GUARDA-SE onde já estava, e o que vae a zero é o motor. Guardá-lo
  // n'um segundo campo seria estado em duplicata, e dous numeros que se podem
  // desencontrar não devolvem «exactamente o que havia». Pedir volume DESMUDA:
  // quem carrega no F11 calado quer ouvir, e é assim que a tecla desmuda e
  // sobe sem caminho proprio.
  bool aplica_mistura(const std::string& original, const ArquivosDasPartes&, const VolumesDasPartes&);
  bool retorna_original(const std::string& original);
  bool alterna_mudo();
  bool mudo() const noexcept;

  Estado estado() const noexcept;
  int volume() const noexcept;
  double posicao() const;
  double duracao() const;

  // O instante inteiro, de uma tomada só. Vide o tractado do Retracto acima.
  Retracto retracto() const;

  // Uma batida do relogio: drena o motor e annuncia o que se moveu. Chama-se
  // de fóra, na cadencia de quem chama.
  void pulsa();

  // ── O ESPECTRO (issue #5), por ACRÉSCIMO. A fonte é emprestada e ANNULAVEL:
  // o nucleo existe sem analisador, e sem elle as bandas sahem em zero. O
  // tocador não sabe o que ha dentro d'ella: não conhece transformada, não
  // conhece PipeWire, e é por esta fronteira que a fachada serve o mesmo dado a
  // quem pergunte, sem que quem pergunte conheça o analisador.
  void observa(FonteDeBandas& fonte) noexcept;
  std::vector<float> bandas() const;

 private:
  void annuncia(Aviso aviso, std::string razao = {});
  void assenta_estado(Estado novo);
  bool tocar_corrente_trancado();
  bool retoma_sessao_trancado();

  // A TRANCA (issue #50): todo punho publico a toma, e é ella que faz o
  // tocador chamavel de mais de um fio sem corrida. O pregão sahe com ella
  // tomada, donde o contracto: ouvinte NÃO chama o tocador de volta, que a
  // tranca não é reentrante e a segunda tomada seria abraço de si mesma.
  mutable std::mutex tranca_;
  Motor& motor_;
  Fila fila_;
  Estado estado_ = Estado::Parado;
  int volume_ = 100;
  GanhosDoEqualizador equalizacao_{};
  bool mudo_ = false;
  bool audio_separado_ = false;
  bool mistura_silenciosa_ = false;
  double ultima_posicao_ = 0.0;
  bool sessao_aguardando_retoma_ = false;
  double duracao_da_sessao_ = 0.0;
  std::uint64_t reproducao_ = 0;
  FonteDeBandas* fonte_ = nullptr;  // emprestada, e nullo é caso legitimo

  mutable std::shared_ptr<const std::string> faixa_cache_;
};

}  // namespace mysong::nucleo

// ══════════════════════════════════════════════════════════════════════════
//   Da lavra do eminente Doutor BRAGA US, Professor de Sciências Mathemáticas
//   e Geómetra desta Casa. Manuscripto lavrado no Anno da Graça de MDCCCXCVIII.
//, Braga Us ✒
// ══════════════════════════════════════════════════════════════════════════
