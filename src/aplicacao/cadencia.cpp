#include "aplicacao/cadencia.hpp"
#include <utility>
namespace mysong::aplicacao {
CadenciaDosServicos::CadenciaDosServicos(std::function<void()> batida,
                                        std::chrono::milliseconds intervalo)
    : fio_dos_servicos_([this, batida = std::move(batida), intervalo] {
        for (;;) {
          {
            std::lock_guard<std::mutex> chave(tranca_);
            if (encerrando_) return;
          }
          batida();
          std::unique_lock<std::mutex> chave(tranca_);
          if (campainha_.wait_for(chave, intervalo, [this] { return encerrando_; })) return;
        }
      }) {}
CadenciaDosServicos::~CadenciaDosServicos() { encerra(); }
void CadenciaDosServicos::encerra() {
  {
    std::lock_guard<std::mutex> chave(tranca_);
    encerrando_ = true;
  }
  campainha_.notify_one();
  if (fio_dos_servicos_.joinable()) fio_dos_servicos_.join();
}
}
