#pragma once
#include <atomic>
#include <condition_variable>
#include <filesystem>
#include <functional>
#include <mutex>
#include <thread>
#include "aplicacao/correio.hpp"
#include "nucleo/estaleiro.hpp"

namespace mysong::aplicacao {
// TRACTADO DA VARREDURA EM FIO PROPRIO.
// O banco e a raiz são copiados. O estaleiro é emprestado e deve sobreviver ao
// trabalhador. O fio captura só esta casa, nunca o estado da janella.
// Pedidos durante uma corrida fundem-se em UMA corrida seguinte. Não se cancela
// uma varredura por outra: ella reconstrue índice, e baixas no meio da corrida
// precisam da passagem seguinte para serem confirmadas.
class TrabalhadorDaVarredura {
 public:
  using Execucao = std::function<std::size_t(const std::atomic_bool&)>;
  TrabalhadorDaVarredura(std::filesystem::path caminho_do_banco,
                         std::filesystem::path raiz_do_acervo,
                         nucleo::Estaleiro* estaleiro = nullptr, Execucao execucao = {});
  ~TrabalhadorDaVarredura();
  TrabalhadorDaVarredura(const TrabalhadorDaVarredura&) = delete;
  TrabalhadorDaVarredura& operator=(const TrabalhadorDaVarredura&) = delete;
  void pede();
  void encerra();
  bool concluiu() const { return concluiu_.load(); }
  // Renomear etiquetas e reconstruir índice não podem correr juntos. O dono da
  // interface tenta esta tranca sem esperar; a varredura a possui na corrida.
  std::mutex& tranca_do_acervo() { return tranca_do_acervo_; }
  CorreioDe<std::size_t> contagem;
  CorreioDe<int> avisos;
  CorreioDe<nucleo::RegistroDaBaixa> indexacao;
  std::atomic_bool acervo_novo{false};
 private:
  void trabalha();
  Execucao execucao_;
  nucleo::Estaleiro* estaleiro_;
  std::mutex tranca_do_acervo_;
  std::mutex tranca_do_pedido_;
  std::condition_variable campainha_;
  bool pedido_pendente_ = true;
  std::atomic_bool encerrando_{false};
  std::atomic_bool concluiu_{false};
  std::thread fio_da_varredura_;
};
}
