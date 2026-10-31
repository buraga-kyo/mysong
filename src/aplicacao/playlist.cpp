#include "aplicacao/playlist.hpp"
#include "nucleo/cancelamento.hpp"
#include <utility>

namespace mysong::aplicacao {
TrabalhadorDaPlaylist::TrabalhadorDaPlaylist(Consulta consulta)
    : consulta_(consulta ? std::move(consulta)
                         : Consulta{[](const PedidoDaPlaylist& pedido,
                                      std::vector<nucleo::Pedido>* pedidos_de_baixa) {
                             std::vector<std::string> enderecos_das_faixas;
                             if (!nucleo::busca_playlist_na_rede(pedido.endereco_da_lista,
                                                                &enderecos_das_faixas)) return false;
                             for (const auto& endereco_da_faixa : enderecos_das_faixas) {
                               nucleo::Pedido pedido_de_baixa;
                               pedido_de_baixa.url = endereco_da_faixa;
                               pedido_de_baixa.fonte = pedido.fonte;
                               pedidos_de_baixa->push_back(std::move(pedido_de_baixa));
                             }
                             return true;
                           }}),
      fio_da_playlist_([this] { trabalha(); }) {}

TrabalhadorDaPlaylist::~TrabalhadorDaPlaylist() { encerra(); }

void TrabalhadorDaPlaylist::pede(std::string endereco_da_lista, nucleo::Fonte fonte) {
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
    if (!endereco_da_lista.empty() && fonte != nucleo::Fonte::Spotify)
      pedido_pendente_ = PedidoDaPlaylist{identificador_vigente_, std::move(endereco_da_lista), fonte};
  }
  campainha_.notify_one();
}

void TrabalhadorDaPlaylist::cancela() { pede({}, nucleo::Fonte::YouTube); }

void TrabalhadorDaPlaylist::encerra() {
  {
    std::lock_guard<std::mutex> chave(tranca_);
    encerrando_ = true;
    ++identificador_vigente_;
    pedido_pendente_.reset();
    if (interrupcao_da_consulta_) interrupcao_da_consulta_->store(true);
    correio_.colhe(nullptr, nullptr);
  }
  campainha_.notify_one();
  if (fio_da_playlist_.joinable()) fio_da_playlist_.join();
}

void TrabalhadorDaPlaylist::trabalha() {
  for (;;) {
    PedidoDaPlaylist pedido;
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
    std::vector<nucleo::Pedido> pedidos_de_baixa;
    std::string recado;
    try {
      const nucleo::EscopoDaBaixa escopo(interrupcao);
      const bool respondeu = consulta_(pedido, &pedidos_de_baixa);
      recado = !respondeu ? "a playlist não respondeu"
                         : (pedidos_de_baixa.empty() ? "a playlist veio vazia"
                            : std::to_string(pedidos_de_baixa.size()) + " faixas encontradas");
    } catch (...) {
      pedidos_de_baixa.clear();
      recado = "a playlist falhou inesperadamente";
    }
    // A mesma guarda vale para successo E excepção. Falha de consulta antiga
    // tambem é resposta antiga; não ganha licença para substituir a lista vigente.
    std::lock_guard<std::mutex> chave(tranca_);
    if (!encerrando_ && pedido.identificador == identificador_vigente_)
      correio_.poe(std::move(pedidos_de_baixa), std::move(recado));
    interrupcao_da_consulta_.reset();
  }
}
}  // namespace mysong::aplicacao
