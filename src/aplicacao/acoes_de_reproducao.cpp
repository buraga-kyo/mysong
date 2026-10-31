#include "aplicacao/acoes_de_reproducao.hpp"
#include <cmath>
#include <utility>

namespace mysong::aplicacao {
AcoesDeReproducao::AcoesDeReproducao(nucleo::Tocador& tocador, nucleo::Projector* projector)
    : tocador_(tocador) {
  if (!projector) return;
  video_ = ControlesDoVideo{
      [projector] { return projector->rodando(); },
      [projector] { return projector->pausada(); },
      [projector] { return projector->pausar(); },
      [projector] { return projector->retomar(); },
      [projector](double segundos) { return projector->buscar(segundos); },
      [projector](double deslocamento) { return projector->buscar_relativo(deslocamento); },
      [projector](int porcento) { return projector->volume(porcento); }};
}
AcoesDeReproducao::AcoesDeReproducao(nucleo::Tocador& tocador, ControlesDoVideo controles_do_video)
    : tocador_(tocador), video_(std::move(controles_do_video)) {}
bool AcoesDeReproducao::tocar_corrente() {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.tocar_corrente();
}
bool AcoesDeReproducao::tocar_lista(const std::vector<std::string>& faixas,
                                  std::size_t indice_da_faixa) {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.tocar_lista(faixas, indice_da_faixa);
}
bool AcoesDeReproducao::ir_para(std::size_t indice_da_faixa) {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.ir_para(indice_da_faixa) && tocador_.tocar_corrente();
}
bool AcoesDeReproducao::pausar() {
  std::lock_guard<std::mutex> chave(tranca_);
  return video_.rodando && video_.rodando() ? video_.pausar() : tocador_.pausar();
}
bool AcoesDeReproducao::retomar() {
  std::lock_guard<std::mutex> chave(tranca_);
  return video_.rodando && video_.rodando() ? video_.retomar() : tocador_.retomar();
}
bool AcoesDeReproducao::alternar_pausa() {
  std::lock_guard<std::mutex> chave(tranca_);
  if (video_.rodando && video_.rodando())
    return video_.pausada() ? video_.retomar() : video_.pausar();
  return tocador_.estado() == nucleo::Estado::Tocando ? tocador_.pausar() : tocador_.retomar();
}
bool AcoesDeReproducao::proxima() {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.proxima();
}
bool AcoesDeReproducao::tocar_a_seguir(const std::string& caminho_da_faixa) {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.tocar_a_seguir(caminho_da_faixa);
}
bool AcoesDeReproducao::retirar_da_prioridade(std::size_t indice_do_pedido,
                                            std::uint64_t revisao_esperada) {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.retirar_da_prioridade(indice_do_pedido, revisao_esperada);
}
bool AcoesDeReproducao::limpar_prioridades(std::uint64_t revisao_esperada) {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.limpar_prioridades(revisao_esperada);
}
bool AcoesDeReproducao::anterior() {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.anterior();
}
bool AcoesDeReproducao::buscar(double segundos, bool relativo) {
  if (!std::isfinite(segundos)) return false;
  std::lock_guard<std::mutex> chave(tranca_);
  if (video_.rodando && video_.rodando())
    return relativo ? video_.buscar_relativo(segundos) : video_.buscar(segundos);
  return tocador_.buscar(relativo ? tocador_.posicao() + segundos : segundos);
}
bool AcoesDeReproducao::volume(int porcento) {
  std::lock_guard<std::mutex> chave(tranca_);
  return video_.rodando && video_.rodando()
      ? video_.volume(nucleo::aparar_volume(porcento)) : tocador_.volume(porcento);
}
bool AcoesDeReproducao::equalizar(const nucleo::GanhosDoEqualizador& ganhos) {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.equalizar(ganhos);
}
void AcoesDeReproducao::embaralhar(bool ligado) {
  std::lock_guard<std::mutex> chave(tranca_);
  tocador_.embaralhar(ligado);
}
bool AcoesDeReproducao::alterna_embaralhar() {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.alterna_embaralhar();
}
void AcoesDeReproducao::repetir(nucleo::Repeticao modo) {
  std::lock_guard<std::mutex> chave(tranca_);
  tocador_.repetir(modo);
}
nucleo::Repeticao AcoesDeReproducao::cicla_repetir() {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.cicla_repetir();
}
bool AcoesDeReproducao::alterna_mudo() {
  std::lock_guard<std::mutex> chave(tranca_);
  return tocador_.alterna_mudo();
}
}
