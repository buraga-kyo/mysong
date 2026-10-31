#include "aplicacao/varredura.hpp"
#include "nucleo/varredura.hpp"
#include <stdexcept>
#include <utility>

namespace mysong::aplicacao {
TrabalhadorDaVarredura::TrabalhadorDaVarredura(
    std::filesystem::path caminho_do_banco, std::filesystem::path raiz_do_acervo,
    nucleo::Estaleiro* estaleiro, Execucao execucao)
    : execucao_(execucao ? std::move(execucao)
        : Execucao{[caminho_do_banco, raiz_do_acervo](const std::atomic_bool& encerrando) {
            nucleo::Varredura varredura(caminho_do_banco, {raiz_do_acervo});
            while (!encerrando.load() && varredura.passo()) {}
            if (encerrando.load()) return std::size_t{0};
            if (varredura.desfecho() != nucleo::Desfecho::Concluido)
              throw std::runtime_error("a varredura não concluiu");
            nucleo::Biblioteca indice_novo(caminho_do_banco);
            return indice_novo.total();
          }}), estaleiro_(estaleiro), fio_da_varredura_([this] { trabalha(); }) {}

TrabalhadorDaVarredura::~TrabalhadorDaVarredura() { encerra(); }
void TrabalhadorDaVarredura::pede() {
  {
    std::lock_guard<std::mutex> chave(tranca_do_pedido_);
    if (encerrando_.load()) return;
    pedido_pendente_ = true;
  }
  campainha_.notify_one();
}
void TrabalhadorDaVarredura::encerra() {
  {
    std::lock_guard<std::mutex> chave(tranca_do_pedido_);
    encerrando_.store(true);
    pedido_pendente_ = false;
  }
  campainha_.notify_one();
  if (fio_da_varredura_.joinable()) fio_da_varredura_.join();
}
void TrabalhadorDaVarredura::trabalha() {
  for (;;) {
    {
      std::unique_lock<std::mutex> chave(tranca_do_pedido_);
      campainha_.wait(chave, [this] { return encerrando_.load() || pedido_pendente_; });
      if (encerrando_.load()) return;
      pedido_pendente_ = false;
    }
    std::lock_guard<std::mutex> chave(tranca_do_acervo_);
    concluiu_.store(false);
    // Só as baixas que já esperavam ANTES da corrida podem ser confirmadas.
    // Uma baixa terminada no meio solicita outra passagem pelos serviços.
    std::vector<nucleo::RegistroDaBaixa> registros_por_indexar;
    try {
      if (estaleiro_)
        for (const auto& registro : estaleiro_->andamento().registros)
          if (registro.estado == nucleo::EstadoDaBaixa::Indexando)
            registros_por_indexar.push_back(registro);
      const auto total_de_faixas = execucao_(encerrando_);
      if (encerrando_.load()) return;
      contagem.poe({total_de_faixas}, {});
      indexacao.poe(std::move(registros_por_indexar), {});
      acervo_novo.store(true);
    } catch (...) {
      if (encerrando_.load()) return;
      avisos.poe({}, "a varredura falhou inesperadamente");
      indexacao.poe(std::move(registros_por_indexar),
          "Arquivo salvo, mas a atualização da biblioteca falhou. Use R para verificar novamente.");
    }
    concluiu_.store(true);
  }
}
}
