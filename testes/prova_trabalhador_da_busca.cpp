#include <doctest/doctest.h>
#include "aplicacao/busca_na_rede.hpp"
#include "nucleo/cancelamento.hpp"
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace {
using mysong::aplicacao::PedidoDaBusca;
using mysong::aplicacao::TrabalhadorDaBusca;
using mysong::nucleo::Achado;
using mysong::nucleo::Fonte;

// Espera limitada: defeito do trabalhador deve reprovar, jamais pendurar a
// bateria inteira. O correio é consultado sem tocar estado privado do fio.
bool espera_resposta(TrabalhadorDaBusca& trabalhador, std::string* recado) {
  const auto prazo = std::chrono::steady_clock::now() + std::chrono::seconds(2);
  while (std::chrono::steady_clock::now() < prazo) {
    if (trabalhador.correio().colhe(nullptr, recado)) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return false;
}
}

TEST_CASE("a busca entrega falha e continua atendendo o pedido seguinte") {
  TrabalhadorDaBusca trabalhador([](const PedidoDaBusca& pedido, std::vector<Achado>*) {
    if (pedido.termo == "falha") throw std::runtime_error("consulta recusada");
    return true;
  });
  trabalhador.pede("falha", Fonte::YouTube);
  std::string recado;
  REQUIRE(espera_resposta(trabalhador, &recado));
  CHECK(recado == "a busca falhou inesperadamente");
  trabalhador.pede("nova tentativa", Fonte::YouTubeMusic);
  REQUIRE(espera_resposta(trabalhador, &recado));
  CHECK(recado == "nada se achou");
}

TEST_CASE("a resposta antiga não revive ao repetir termo e fonte") {
  // O primeiro A segura o fio até observar cancelamento. Enquanto elle está
  // ocupado encommendam-se B e outro A. O segundo A deve ter numero novo;
  // a excepção tardia do primeiro tampouco pode passar pela guarda.
  std::mutex tranca;
  std::condition_variable campainha;
  bool primeira_consulta_entrou = false;
  std::vector<PedidoDaBusca> pedidos_recebidos;
  TrabalhadorDaBusca trabalhador([&](const PedidoDaBusca& pedido, std::vector<Achado>*) {
    bool primeira_consulta = false;
    {
      std::lock_guard<std::mutex> chave(tranca);
      primeira_consulta = pedidos_recebidos.empty();
      pedidos_recebidos.push_back(pedido);
      if (primeira_consulta) primeira_consulta_entrou = true;
    }
    campainha.notify_one();
    if (primeira_consulta) {
      const auto prazo = std::chrono::steady_clock::now() + std::chrono::seconds(2);
      while (!mysong::nucleo::baixa_interrompida() && std::chrono::steady_clock::now() < prazo)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      throw std::runtime_error("primeira resposta atrasada");
    }
    return true;
  });
  trabalhador.pede("A", Fonte::YouTube, 7);
  {
    std::unique_lock<std::mutex> chave(tranca);
    REQUIRE(campainha.wait_for(chave, std::chrono::seconds(2), [&] { return primeira_consulta_entrou; }));
  }
  trabalhador.pede("B", Fonte::YouTube);
  trabalhador.pede("A", Fonte::YouTube, 9);
  std::string recado;
  REQUIRE(espera_resposta(trabalhador, &recado));
  CHECK(recado == "nada se achou");
  trabalhador.encerra();
  REQUIRE(pedidos_recebidos.size() >= 2);
  CHECK(pedidos_recebidos.front().limite_de_achados == 7);
  CHECK(pedidos_recebidos.back().limite_de_achados == 9);
  CHECK(pedidos_recebidos.front().identificador != pedidos_recebidos.back().identificador);
}

TEST_CASE("trocar para Spotify descarta resposta guardada sem consultar a rede") {
  std::atomic<int> consultas_realizadas{0};
  TrabalhadorDaBusca trabalhador([&](const PedidoDaBusca&, std::vector<Achado>*) {
    ++consultas_realizadas;
    return true;
  });
  trabalhador.pede("termo", Fonte::YouTube);
  const auto prazo = std::chrono::steady_clock::now() + std::chrono::seconds(2);
  while (trabalhador.correio().geracao() == 0 && std::chrono::steady_clock::now() < prazo)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  REQUIRE(trabalhador.correio().geracao() == 1);
  trabalhador.pede("termo", Fonte::Spotify);
  trabalhador.encerra();
  CHECK(consultas_realizadas.load() == 1);
  CHECK_FALSE(trabalhador.correio().colhe(nullptr, nullptr));
}

TEST_CASE("encerrar a busca cancela a consulta activa e espera o fio") {
  std::mutex tranca;
  std::condition_variable campainha;
  bool consulta_entrou = false;
  std::atomic<bool> consulta_viu_cancelamento{false};
  TrabalhadorDaBusca trabalhador([&](const PedidoDaBusca&, std::vector<Achado>*) {
    {
      std::lock_guard<std::mutex> chave(tranca);
      consulta_entrou = true;
    }
    campainha.notify_one();
    const auto prazo = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (!mysong::nucleo::baixa_interrompida() && std::chrono::steady_clock::now() < prazo)
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    consulta_viu_cancelamento.store(mysong::nucleo::baixa_interrompida());
    return true;
  });
  trabalhador.pede("termo", Fonte::YouTube);
  {
    std::unique_lock<std::mutex> chave(tranca);
    REQUIRE(campainha.wait_for(chave, std::chrono::seconds(2), [&] { return consulta_entrou; }));
  }
  trabalhador.encerra();
  CHECK(consulta_viu_cancelamento.load());
  CHECK_FALSE(trabalhador.correio().colhe(nullptr, nullptr));
  trabalhador.encerra();
}

TEST_CASE("o destructor da busca acorda e espera o trabalhador ocioso") {
  TrabalhadorDaBusca trabalhador;
  // Sem pedido, o fio pode estar entrando na espera ou já adormecido.
  // O destructor deve resolver ambas as ordens de chegada.
}
