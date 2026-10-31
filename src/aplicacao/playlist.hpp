#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "aplicacao/correio.hpp"
#include "nucleo/aquisicao.hpp"

namespace mysong::aplicacao {

// TRACTADO DO TRABALHADOR DAS PLAYLISTS.
// DOMÍNIO: endereço e fonte copiados juntos, sem referencia para a janella.
// CONTRA-DOMÍNIO: pedidos de baixa na ordem da lista, ou recado da falha.
// INVARIANTE: enumerar não baixa. Só o fio da interface encommenda as faixas.
// O numero distingue inclusive duas leituras seguidas da mesma URL.
struct PedidoDaPlaylist {
  std::uint64_t identificador = 0;
  std::string endereco_da_lista;
  nucleo::Fonte fonte = nucleo::Fonte::YouTube;
};

class TrabalhadorDaPlaylist {
 public:
  // A consulta substituivel deixa a bateria controlar a chegada da resposta
  // sem rede nem processo externo. No uso habitual enumeram-se as URLs pelo nucleo.
  // O contexto de cancelamento do nucleo fica armado durante toda a consulta.
  using Consulta = std::function<bool(const PedidoDaPlaylist&, std::vector<nucleo::Pedido>*)>;
  explicit TrabalhadorDaPlaylist(Consulta consulta = {});
  ~TrabalhadorDaPlaylist();
  TrabalhadorDaPlaylist(const TrabalhadorDaPlaylist&) = delete;
  TrabalhadorDaPlaylist& operator=(const TrabalhadorDaPlaylist&) = delete;

  void pede(std::string endereco_da_lista, nucleo::Fonte fonte);
  // Invalida inclusive resposta já posta e ainda não colhida. Serve tambem
  // quando a fonte muda para Spotify, cuja consulta é local á interface.
  void cancela();
  // Fecha os pedidos, interrompe a consulta e espera o fio. Só o fio dono
  // chama encerra; repetir a chamada depois de encerrado é consentido.
  void encerra();
  CorreioDe<nucleo::Pedido>& correio() { return correio_; }

 private:
  void trabalha();
  Consulta consulta_;
  std::mutex tranca_;
  std::condition_variable campainha_;
  bool encerrando_ = false;
  std::uint64_t identificador_vigente_ = 0;
  std::optional<PedidoDaPlaylist> pedido_pendente_;
  std::shared_ptr<std::atomic_bool> interrupcao_da_consulta_;
  CorreioDe<nucleo::Pedido> correio_;
  // Ultimo a nascer, primeiro a ser esperado: trabalha só encontra membros
  // construidos. O destructor espera o fio ANTES de qualquer membro morrer.
  std::thread fio_da_playlist_;
};
}  // namespace mysong::aplicacao
