#pragma once
#include <chrono>
#include <condition_variable>
#include <functional>
#include <mutex>
#include <thread>

namespace mysong::aplicacao {
// Um relogio de serviços, sem terminal nem quadro. A primeira batida é immediata;
// as seguintes esperam o intervalo DEPOIS da batida, sem tentar recuperar atraso
// com uma rajada. Encerrar acorda a espera e aguarda a batida activa terminar.
// O chamador deve manter vivos os recursos da funcção até encerrar o relogio.
// A batida não lança excepção para fóra do fio; cada serviço trata suas falhas.
// Iniciar e encerrar pertencem ao fio dono, nunca ao proprio callback.
class CadenciaDosServicos {
 public:
  explicit CadenciaDosServicos(std::function<void()> batida,
      std::chrono::milliseconds intervalo = std::chrono::milliseconds(50));
  ~CadenciaDosServicos();
  CadenciaDosServicos(const CadenciaDosServicos&) = delete;
  CadenciaDosServicos& operator=(const CadenciaDosServicos&) = delete;
  void encerra();
 private:
  std::mutex tranca_;
  std::condition_variable campainha_;
  bool encerrando_ = false;
  std::thread fio_dos_servicos_;
};
}
