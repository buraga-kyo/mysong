#include "aplicacao/busca_na_rede.hpp"
#include "nucleo/cancelamento.hpp"
#include <utility>

namespace mysong::aplicacao {
TrabalhadorDaBusca::TrabalhadorDaBusca(Consulta consulta)
    : consulta_(consulta ? std::move(consulta)
                         : Consulta{[](const PedidoDaBusca& pedido,
                                      std::vector<nucleo::Achado>* achados) {
                             return nucleo::busca_na_rede(pedido.termo, pedido.fonte,
                                                          pedido.limite_de_achados, achados);
                           }}),
      fio_da_busca_([this] { trabalha(); }) {}

TrabalhadorDaBusca::~TrabalhadorDaBusca() { encerra(); }

void TrabalhadorDaBusca::pede(std::string termo, nucleo::Fonte fonte,
                              int limite_de_achados) {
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
    if (!termo.empty() && fonte != nucleo::Fonte::Spotify)
      pedido_pendente_ = PedidoDaBusca{identificador_vigente_, std::move(termo),
                                     fonte, limite_de_achados};
  }
  campainha_.notify_one();
}

void TrabalhadorDaBusca::cancela() { pede({}, nucleo::Fonte::YouTube); }

void TrabalhadorDaBusca::encerra() {
  {
    std::lock_guard<std::mutex> chave(tranca_);
    encerrando_ = true;
    ++identificador_vigente_;
    pedido_pendente_.reset();
    if (interrupcao_da_consulta_) interrupcao_da_consulta_->store(true);
    correio_.colhe(nullptr, nullptr);
  }
  campainha_.notify_one();
  if (fio_da_busca_.joinable()) fio_da_busca_.join();
}

void TrabalhadorDaBusca::trabalha() {
  for (;;) {
    PedidoDaBusca pedido;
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
    std::vector<nucleo::Achado> achados;
    std::string recado;
    try {
      const nucleo::EscopoDaBaixa escopo(interrupcao);
      const bool respondeu = consulta_(pedido, &achados);
      recado = !respondeu ? "a busca não respondeu: ha yt-dlp e ha rede?"
                         : (achados.empty() ? "nada se achou" : "achados na rede");
    } catch (...) {
      achados.clear();
      recado = "a busca falhou inesperadamente";
    }
    // A mesma guarda vale para successo E excepção. Falha de consulta antiga
    // tambem é resposta antiga; não ganha licença para apagar achados novos.
    std::lock_guard<std::mutex> chave(tranca_);
    if (!encerrando_ && pedido.identificador == identificador_vigente_)
      correio_.poe(std::move(achados), std::move(recado));
    interrupcao_da_consulta_.reset();
  }
}
}  // namespace mysong::aplicacao
