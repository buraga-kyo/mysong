#pragma once
#include "nucleo/tocador.hpp"
#include "nucleo/video.hpp"
#include <mutex>
#include <functional>

namespace mysong::aplicacao {
// TRACTADO DAS ACÇÕES DE REPRODUCÇÃO.
// Uma intenção tem uma só casa, venha da tecla, rato, socket ou barramento.
// O tocador continua dono da fila, dos modos e do aparo de volume e posição.
// Esta casa decide o DESTINO: pausa, retomada, busca e volume vão ao video
// quando elle está vivo. Avançar, retroceder e modos pertencem á fila de audio.
// Mudo conserva o contracto antigo: cala o motor de audio, não o projector.
// Os recursos são emprestados e precisam sobreviver a esta casa.
// O destino de video expõe só as operações usadas pelas acções. A fabrica
// habitual adapta o Projector; a bateria fornece comandos de mentira para
// demonstrar o encaminhamento sem abrir janella nem processo de video.
struct ControlesDoVideo {
  std::function<bool()> rodando, pausada, pausar, retomar;
  std::function<bool(double)> buscar, buscar_relativo;
  std::function<bool(int)> volume;
};
class AcoesDeReproducao {
 public:
  explicit AcoesDeReproducao(nucleo::Tocador& tocador, nucleo::Projector* projector = nullptr);
  AcoesDeReproducao(nucleo::Tocador& tocador, ControlesDoVideo controles_do_video);
  bool tocar_corrente();
  bool tocar_lista(const std::vector<std::string>& faixas, std::size_t indice_da_faixa);
  bool ir_para(std::size_t indice_da_faixa);
  bool pausar();
  bool retomar();
  bool alternar_pausa();
  bool proxima();
  bool tocar_a_seguir(const std::string& caminho_da_faixa);
  bool retirar_da_prioridade(std::size_t indice_do_pedido, std::uint64_t revisao_esperada);
  bool limpar_prioridades(std::uint64_t revisao_esperada);
  bool anterior();
  bool buscar(double segundos, bool relativo = false);
  bool volume(int porcento);
  bool equalizar(const nucleo::GanhosDoEqualizador& ganhos);
  void embaralhar(bool ligado);
  bool alterna_embaralhar();
  void repetir(nucleo::Repeticao modo);
  nucleo::Repeticao cicla_repetir();
  bool alterna_mudo();
 private:
  // Serializa decisões compostas entre as entradas. Não se toma esta tranca
  // para ler o estado visual: cada recurso já protege as suas proprias leituras.
  std::mutex tranca_;
  nucleo::Tocador& tocador_;
  ControlesDoVideo video_;
};
}
