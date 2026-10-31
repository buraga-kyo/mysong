// TRACTADO DA PROVA DO TRABALHADOR DO CATALOGO.
// Aqui a rede é substituida por consulta de mentira. As esperas têm prazo:
// trabalhador defeituoso reprova a bateria em vez de deixa-la presa sem fim.
// A entrega é aferida pelo correio publico, como a interface a receberia.
#include <doctest/doctest.h>
#include "aplicacao/catalogo.hpp"
#include "nucleo/cancelamento.hpp"
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdexcept>
#include <thread>

namespace {
using mysong::aplicacao::PedidoDoCatalogo;
using mysong::aplicacao::TrabalhadorDoCatalogo;
using mysong::nucleo::Catalogo;

bool espera_catalogo(TrabalhadorDoCatalogo& trabalhador,
                    std::vector<Catalogo>* catalogos, std::string* recado) {
  const auto prazo = std::chrono::steady_clock::now() + std::chrono::seconds(2);
  while (std::chrono::steady_clock::now() < prazo) {
    if (trabalhador.correio().colhe(catalogos, recado)) return true;
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  return false;
}
}

TEST_CASE("o trabalhador do catalogo entrega faixas e distingue vazio de falha") {
  TrabalhadorDoCatalogo trabalhador([](const PedidoDoCatalogo& pedido, Catalogo* catalogo) {
    if (pedido.endereco_da_lista == "falha") return false;
    if (pedido.endereco_da_lista == "vazia") return true;
    catalogo->nome = "Lista da casa";
    mysong::nucleo::FaixaDoCatalogo faixa;
    faixa.titulo = "Canção da casa";
    faixa.artista = "Artista da casa";
    faixa.numero = 1;
    catalogo->faixas.push_back(faixa);
    return true;
  });
  trabalhador.pede("lista completa");
  std::vector<Catalogo> catalogos;
  std::string recado;
  REQUIRE(espera_catalogo(trabalhador, &catalogos, &recado));
  REQUIRE(catalogos.size() == 1);
  CHECK(catalogos.front().nome == "Lista da casa");
  REQUIRE(catalogos.front().faixas.size() == 1);
  CHECK(catalogos.front().faixas.front().titulo == "Canção da casa");
  CHECK(recado == "1 faixas: enter baixa a eleita, T baixa todas");
  trabalhador.pede("vazia");
  REQUIRE(espera_catalogo(trabalhador, &catalogos, &recado));
  REQUIRE(catalogos.size() == 1);
  CHECK(catalogos.front().faixas.empty());
  CHECK(recado == "a lista veio vazia");
  trabalhador.pede("falha");
  REQUIRE(espera_catalogo(trabalhador, &catalogos, &recado));
  CHECK(recado == "não é playlist do Spotify, ou a rede não respondeu");
}

TEST_CASE("excepcao no catalogo entrega recado e permite a consulta seguinte") {
  TrabalhadorDoCatalogo trabalhador([](const PedidoDoCatalogo& pedido, Catalogo*) {
    if (pedido.endereco_da_lista == "falha") throw std::runtime_error("recusa da consulta");
    return true;
  });
  trabalhador.pede("falha");
  std::vector<Catalogo> catalogos;
  std::string recado;
  REQUIRE(espera_catalogo(trabalhador, &catalogos, &recado));
  CHECK(catalogos.empty());
  CHECK(recado == "o catalogo falhou inesperadamente");
  trabalhador.pede("nova lista");
  REQUIRE(espera_catalogo(trabalhador, &catalogos, &recado));
  CHECK(recado == "a lista veio vazia");
}

TEST_CASE("catalogo antigo não revive ao repetir o endereco da lista") {
  // O torniquete segura a primeira consulta até TODOS os pedidos estarem
  // postos. Não se depende da velocidade do escalonador para fundir B em A.
  std::mutex tranca;
  std::condition_variable campainha;
  bool primeira_consulta_entrou = false;
  bool primeira_consulta_liberada = false;
  std::vector<PedidoDoCatalogo> pedidos_recebidos;
  for (const bool primeira_consulta_lanca : {false, true}) {
    primeira_consulta_entrou = false;
    primeira_consulta_liberada = false;
    pedidos_recebidos.clear();
    TrabalhadorDoCatalogo trabalhador([&](const PedidoDoCatalogo& pedido, Catalogo* catalogo) {
      std::unique_lock<std::mutex> chave(tranca);
      pedidos_recebidos.push_back(pedido);
      if (pedidos_recebidos.size() == 1) {
        primeira_consulta_entrou = true;
        campainha.notify_all();
        campainha.wait_for(chave, std::chrono::seconds(2), [&] { return primeira_consulta_liberada; });
        if (primeira_consulta_lanca) throw std::runtime_error("recado antigo");
        catalogo->nome = "resposta antiga";
      } else {
        catalogo->nome = "resposta vigente";
      }
      return true;
    });
    trabalhador.pede("A");
    {
      std::unique_lock<std::mutex> chave(tranca);
      REQUIRE(campainha.wait_for(chave, std::chrono::seconds(2), [&] { return primeira_consulta_entrou; }));
    }
    trabalhador.pede("B");
    trabalhador.pede("A");
    {
      std::lock_guard<std::mutex> chave(tranca);
      primeira_consulta_liberada = true;
    }
    campainha.notify_all();
    std::vector<Catalogo> catalogos;
    std::string recado;
    REQUIRE(espera_catalogo(trabalhador, &catalogos, &recado));
    REQUIRE(catalogos.size() == 1);
    CHECK(catalogos.front().nome == "resposta vigente");
    trabalhador.encerra();
    REQUIRE(pedidos_recebidos.size() == 2);
    CHECK(pedidos_recebidos.front().endereco_da_lista == "A");
    CHECK(pedidos_recebidos.back().endereco_da_lista == "A");
    CHECK(pedidos_recebidos.front().identificador != pedidos_recebidos.back().identificador);
  }
}

TEST_CASE("novo pedido do catalogo limpa resposta que a tela ainda não colheu") {
  // O segundo pedido é vazio: invalida o primeiro e não consulta a rede.
  std::atomic<int> consultas_realizadas{0};
  TrabalhadorDoCatalogo trabalhador([&](const PedidoDoCatalogo&, Catalogo*) {
    ++consultas_realizadas;
    return true;
  });
  trabalhador.pede("lista antiga");
  const auto prazo = std::chrono::steady_clock::now() + std::chrono::seconds(2);
  while (trabalhador.correio().geracao() == 0 && std::chrono::steady_clock::now() < prazo)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  REQUIRE(trabalhador.correio().geracao() == 1);
  trabalhador.pede({});
  CHECK_FALSE(trabalhador.correio().colhe(nullptr, nullptr));
  trabalhador.encerra();
  CHECK(consultas_realizadas.load() == 1);
}

TEST_CASE("encerrar catalogo interrompe consulta activa e recusa pedidos novos") {
  std::mutex tranca;
  std::condition_variable campainha;
  bool consulta_entrou = false;
  std::atomic<bool> consulta_viu_cancelamento{false};
  std::atomic<int> consultas_realizadas{0};
  TrabalhadorDoCatalogo trabalhador([&](const PedidoDoCatalogo&, Catalogo*) {
    ++consultas_realizadas;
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
  trabalhador.pede("lista demorada");
  {
    std::unique_lock<std::mutex> chave(tranca);
    REQUIRE(campainha.wait_for(chave, std::chrono::seconds(2), [&] { return consulta_entrou; }));
  }
  trabalhador.encerra();
  CHECK(consulta_viu_cancelamento.load());
  trabalhador.pede("pedido depois do fim");
  trabalhador.encerra();
  CHECK(consultas_realizadas.load() == 1);
  CHECK_FALSE(trabalhador.correio().colhe(nullptr, nullptr));
}

TEST_CASE("destructor do catalogo espera trabalhador ocioso") {
  TrabalhadorDoCatalogo trabalhador;
}

TEST_CASE("catalogo com cancelamento previo não abre consulta de rede") {
  // A URL é valida: sem a guarda o caminho tentaria rede de verdade.
  const auto interrupcao = std::make_shared<std::atomic_bool>(true);
  const mysong::nucleo::EscopoDaBaixa escopo(interrupcao);
  Catalogo catalogo;
  catalogo.nome = "preservado";
  CHECK_FALSE(mysong::nucleo::busca_catalogo("spotify:playlist:ListaValida", &catalogo));
  CHECK(catalogo.nome == "preservado");
}
