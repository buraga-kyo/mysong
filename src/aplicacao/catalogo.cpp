#include "aplicacao/catalogo.hpp"
#include "nucleo/cancelamento.hpp"
#include <utility>

namespace mysong::aplicacao {
TrabalhadorDoCatalogo::TrabalhadorDoCatalogo(Consulta consulta)
    : consulta_(consulta ? std::move(consulta)
                         : Consulta{[](const PedidoDoCatalogo& pedido,
                                      nucleo::Catalogo* catalogo) {
                             return nucleo::busca_catalogo(pedido.endereco_da_lista, catalogo);
                           }}),
      fio_do_catalogo_([this] { trabalha(); }) {}

TrabalhadorDoCatalogo::~TrabalhadorDoCatalogo() { encerra(); }

void TrabalhadorDoCatalogo::pede(std::string endereco_da_lista) {
  {
    std::lock_guard<std::mutex> chave(tranca_);
    if (encerrando_) return;
    ++identificador_vigente_;
    if (interrupcao_da_consulta_) interrupcao_da_consulta_->store(true);
    // Limpa tambem a resposta que chegou enquanto um prompt segurava a tela.
    // A publicação toma esta mesma tranca: resposta velha não entra entre a
    // limpeza e a mudança de numero. O consumidor é o proprio fio chamador.
    correio_.colhe(nullptr, nullptr);
    pedido_pendente_.reset();
    if (!endereco_da_lista.empty())
      pedido_pendente_ = PedidoDoCatalogo{identificador_vigente_, std::move(endereco_da_lista)};
  }
  campainha_.notify_one();
}

void TrabalhadorDoCatalogo::cancela() { pede({}); }

void TrabalhadorDoCatalogo::encerra() {
  {
    std::lock_guard<std::mutex> chave(tranca_);
    encerrando_ = true;
    ++identificador_vigente_;
    pedido_pendente_.reset();
    if (interrupcao_da_consulta_) interrupcao_da_consulta_->store(true);
    correio_.colhe(nullptr, nullptr);
  }
  campainha_.notify_one();
  if (fio_do_catalogo_.joinable()) fio_do_catalogo_.join();
}

void TrabalhadorDoCatalogo::trabalha() {
  for (;;) {
    PedidoDoCatalogo pedido;
    std::shared_ptr<std::atomic_bool> interrupcao;
    {
      std::unique_lock<std::mutex> chave(tranca_);
      campainha_.wait(chave, [this] { return encerrando_ || pedido_pendente_.has_value(); });
      if (encerrando_) return;
      pedido = std::move(*pedido_pendente_);
      pedido_pendente_.reset();
      interrupcao = std::make_shared<std::atomic_bool>(false);
      interrupcao_da_consulta_ = interrupcao;
    }
    nucleo::Catalogo catalogo;
    bool houve_excepcao = false;
    std::string recado;
    try {
      const nucleo::EscopoDaBaixa escopo(interrupcao);
      const bool respondeu = consulta_(pedido, &catalogo);
      recado = !respondeu ? "não é playlist do Spotify, ou a rede não respondeu"
                         : (catalogo.faixas.empty() ? "a lista veio vazia"
                            : std::to_string(catalogo.faixas.size()) +
                                  " faixas: enter baixa a eleita, T baixa todas");
    } catch (...) {
      houve_excepcao = true;
      recado = "o catalogo falhou inesperadamente";
    }
    // A mesma guarda vale para successo E excepção. Falha de consulta antiga
    // tambem é resposta antiga; não ganha licença para apagar o catalogo novo.
    std::lock_guard<std::mutex> chave(tranca_);
    if (!encerrando_ && pedido.identificador == identificador_vigente_) {
      // O correio partilhado transporta vector. Um catalogo ocupa uma posição;
      // excepção entrega vector vazio, preservando o contracto da interface.
      correio_.poe(houve_excepcao ? std::vector<nucleo::Catalogo>{}
                                  : std::vector<nucleo::Catalogo>{std::move(catalogo)},
                   std::move(recado));
    }
    interrupcao_da_consulta_.reset();
  }
}
}  // namespace mysong::aplicacao
