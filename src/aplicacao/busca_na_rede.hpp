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

// TRACTADO DO TRABALHADOR DA BUSCA.
// DOMÍNIO: termo, fonte e limite copiados no acto da encommenda.
// CONTRA-DOMÍNIO: achados e recado, entregues uma vez pelo correio.
// INVARIANTE: o fio não conhece tela, navegador nem variavel da janella.
// Cada pedido tem numero proprio, mesmo quando repete termo e fonte. Assim
// procurar A, depois B, depois A não ressuscita a resposta do primeiro A.
struct PedidoDaBusca {
  std::uint64_t identificador = 0;
  std::string termo;
  nucleo::Fonte fonte = nucleo::Fonte::YouTube;
  int limite_de_achados = 15;
};

class TrabalhadorDaBusca {
 public:
  // A consulta substituivel deixa a bateria controlar a chegada da resposta
  // sem rede nem processo externo. No uso habitual chama-se busca_na_rede.
  // O contexto de cancelamento do nucleo fica armado durante toda a consulta.
  using Consulta = std::function<bool(const PedidoDaBusca&, std::vector<nucleo::Achado>*)>;
  explicit TrabalhadorDaBusca(Consulta consulta = {});
  ~TrabalhadorDaBusca();
  TrabalhadorDaBusca(const TrabalhadorDaBusca&) = delete;
  TrabalhadorDaBusca& operator=(const TrabalhadorDaBusca&) = delete;

  void pede(std::string termo, nucleo::Fonte fonte, int limite_de_achados = 15);
  // Invalida inclusive resposta já posta e ainda não colhida. Serve tambem
  // quando a fonte muda para Spotify, cuja consulta é local á interface.
  void cancela();
  // Fecha os pedidos, interrompe a consulta e espera o fio. Só o fio dono
  // chama encerra; repetir a chamada depois de encerrado é consentido.
  void encerra();
  CorreioDe<nucleo::Achado>& correio() { return correio_; }

 private:
  void trabalha();
  Consulta consulta_;
  std::mutex tranca_;
  std::condition_variable campainha_;
  bool encerrando_ = false;
  std::uint64_t identificador_vigente_ = 0;
  std::optional<PedidoDaBusca> pedido_pendente_;
  std::shared_ptr<std::atomic_bool> interrupcao_da_consulta_;
  CorreioDe<nucleo::Achado> correio_;
  // Ultimo a nascer, primeiro a ser esperado: trabalha só encontra membros
  // construidos. O destructor espera o fio ANTES de qualquer membro morrer.
  std::thread fio_da_busca_;
};
}  // namespace mysong::aplicacao
