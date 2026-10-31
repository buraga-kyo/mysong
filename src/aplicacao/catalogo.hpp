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
#include "nucleo/catalogo.hpp"

namespace mysong::aplicacao {

// TRACTADO DO TRABALHADOR DO CATALOGO.
// DOMÍNIO: endereço da lista copiado no acto da encommenda.
// CONTRA-DOMÍNIO: um catalogo e o recado que explica o desfecho.
// INVARIANTE: o fio não toma emprestada variavel da janella nem toca navegador.
// A mesma URL pedida de novo recebe outro numero: resposta do primeiro pedido
// não pode passar por resposta do segundo só porque ambos nomeiam a mesma lista.
struct PedidoDoCatalogo {
  std::uint64_t identificador = 0;
  std::string endereco_da_lista;
};

class TrabalhadorDoCatalogo {
 public:
  // A consulta substituivel deixa a bateria controlar a chegada da resposta
  // sem rede nem terminal. No uso habitual chama-se busca_catalogo.
  // O contexto de cancelamento do nucleo fica armado durante toda a consulta.
  using Consulta = std::function<bool(const PedidoDoCatalogo&, nucleo::Catalogo*)>;
  explicit TrabalhadorDoCatalogo(Consulta consulta = {});
  ~TrabalhadorDoCatalogo();
  TrabalhadorDoCatalogo(const TrabalhadorDoCatalogo&) = delete;
  TrabalhadorDoCatalogo& operator=(const TrabalhadorDoCatalogo&) = delete;

  void pede(std::string endereco_da_lista);
  // Invalida inclusive resposta já posta e ainda não colhida. Serve tambem
  // quando se abandona uma importação sem esperar a rede responder.
  void cancela();
  // Fecha os pedidos, interrompe a consulta e espera o fio. Só o fio dono
  // chama encerra; repetir a chamada depois de encerrado é consentido.
  void encerra();
  CorreioDe<nucleo::Catalogo>& correio() { return correio_; }

 private:
  void trabalha();
  Consulta consulta_;
  std::mutex tranca_;
  std::condition_variable campainha_;
  bool encerrando_ = false;
  std::uint64_t identificador_vigente_ = 0;
  std::optional<PedidoDoCatalogo> pedido_pendente_;
  std::shared_ptr<std::atomic_bool> interrupcao_da_consulta_;
  CorreioDe<nucleo::Catalogo> correio_;
  // Ultimo a nascer, primeiro a ser esperado: trabalha só encontra membros
  // construidos. O destructor espera o fio ANTES de qualquer membro morrer.
  std::thread fio_do_catalogo_;
};
}  // namespace mysong::aplicacao
