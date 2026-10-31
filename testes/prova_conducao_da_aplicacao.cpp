// TRACTADO DA PROVA DA CONDUCÇÃO.
// Nenhum caso abre terminal, placa de som ou rede. Os torniquetes prendem a
// primeira obra para provar o que acontece DURANTE ella, sem apostar na sorte
// do escalonador. Toda espera tem prazo, para defeito virar reprovação.
#include <doctest/doctest.h>
#include "aplicacao/playlist.hpp"
#include "aplicacao/varredura.hpp"
#include "aplicacao/cadencia.hpp"
#include "nucleo/cancelamento.hpp"
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <stdexcept>

namespace {
using namespace std::chrono_literals;
template <class Condicao>
bool espera_ate(Condicao condicao) {
  const auto prazo = std::chrono::steady_clock::now() + 2s;
  while (std::chrono::steady_clock::now() < prazo) {
    if (condicao()) return true;
    std::this_thread::sleep_for(1ms);
  }
  return false;
}
}

TEST_CASE("playlist entrega pedidos na ordem e conserva a fonte copiada") {
  using namespace mysong;
  aplicacao::TrabalhadorDaPlaylist trabalhador(
      [](const aplicacao::PedidoDaPlaylist& pedido, std::vector<nucleo::Pedido>* faixas) {
        for (const auto& endereco : {"primeira", "segunda"}) {
          nucleo::Pedido faixa;
          faixa.url = endereco;
          faixa.fonte = pedido.fonte;
          faixas->push_back(faixa);
        }
        return pedido.endereco_da_lista == "lista";
      });
  trabalhador.pede("lista", nucleo::Fonte::YouTubeMusic);
  std::vector<nucleo::Pedido> faixas;
  std::string recado;
  REQUIRE(espera_ate([&] { return trabalhador.correio().colhe(&faixas, &recado); }));
  REQUIRE(faixas.size() == 2);
  CHECK(faixas.front().url == "primeira");
  CHECK(faixas.back().url == "segunda");
  CHECK(faixas.back().fonte == nucleo::Fonte::YouTubeMusic);
  CHECK(recado == "2 faixas encontradas");
}

TEST_CASE("playlist substituida descarta a falha antiga e cancela consulta activa") {
  using namespace mysong;
  std::mutex tranca;
  std::condition_variable campainha;
  bool consulta_entrou = false;
  bool consulta_liberada = false;
  std::atomic_bool viu_cancelamento{false};
  std::vector<std::uint64_t> numeros_recebidos;
  aplicacao::TrabalhadorDaPlaylist trabalhador(
      [&](const aplicacao::PedidoDaPlaylist& pedido, std::vector<nucleo::Pedido>*) {
        std::unique_lock<std::mutex> chave(tranca);
        numeros_recebidos.push_back(pedido.identificador);
        if (numeros_recebidos.size() == 1) {
          consulta_entrou = true;
          campainha.notify_all();
          campainha.wait_for(chave, 2s, [&] { return consulta_liberada; });
          viu_cancelamento.store(nucleo::baixa_interrompida());
          throw std::runtime_error("falha antiga");
        }
        return true;
      });
  trabalhador.pede("A", nucleo::Fonte::YouTube);
  {
    std::unique_lock<std::mutex> chave(tranca);
    REQUIRE(campainha.wait_for(chave, 2s, [&] { return consulta_entrou; }));
  }
  trabalhador.pede("B", nucleo::Fonte::YouTube);
  trabalhador.pede("A", nucleo::Fonte::YouTube);
  {
    std::lock_guard<std::mutex> chave(tranca);
    consulta_liberada = true;
  }
  campainha.notify_all();
  std::string recado;
  REQUIRE(espera_ate([&] { return trabalhador.correio().colhe(nullptr, &recado); }));
  CHECK(recado == "a playlist veio vazia");
  trabalhador.encerra();
  CHECK(viu_cancelamento.load());
  REQUIRE(numeros_recebidos.size() == 2);
  CHECK(numeros_recebidos.front() != numeros_recebidos.back());
}

TEST_CASE("playlist distingue falha e excepcao e encerra consulta activa") {
  using namespace mysong;
  std::atomic_bool consulta_entrou{false};
  std::atomic_bool viu_cancelamento{false};
  aplicacao::TrabalhadorDaPlaylist trabalhador(
      [&](const aplicacao::PedidoDaPlaylist& pedido, std::vector<nucleo::Pedido>*) {
        if (pedido.endereco_da_lista == "excepcao") throw std::runtime_error("falha");
        if (pedido.endereco_da_lista == "falha") return false;
        consulta_entrou.store(true);
        espera_ate([&] { return nucleo::baixa_interrompida(); });
        viu_cancelamento.store(nucleo::baixa_interrompida());
        return true;
      });
  std::string recado;
  trabalhador.pede("falha", nucleo::Fonte::YouTube);
  REQUIRE(espera_ate([&] { return trabalhador.correio().colhe(nullptr, &recado); }));
  CHECK(recado == "a playlist não respondeu");
  trabalhador.pede("excepcao", nucleo::Fonte::YouTube);
  REQUIRE(espera_ate([&] { return trabalhador.correio().colhe(nullptr, &recado); }));
  CHECK(recado == "a playlist falhou inesperadamente");
  trabalhador.pede("demorada", nucleo::Fonte::YouTube);
  REQUIRE(espera_ate([&] { return consulta_entrou.load(); }));
  trabalhador.encerra();
  CHECK(viu_cancelamento.load());
  CHECK_FALSE(trabalhador.correio().colhe(nullptr, nullptr));
  trabalhador.encerra();
}

TEST_CASE("varredura funde pedidos durante corrida sem perder a passagem seguinte") {
  using namespace mysong;
  std::mutex tranca;
  std::condition_variable campainha;
  bool primeira_corrida_entrou = false;
  bool primeira_corrida_liberada = false;
  std::atomic<int> corridas{0};
  aplicacao::TrabalhadorDaVarredura trabalhador({}, {}, nullptr,
      [&](const std::atomic_bool&) {
        const int numero_da_corrida = ++corridas;
        if (numero_da_corrida == 1) {
          std::unique_lock<std::mutex> chave(tranca);
          primeira_corrida_entrou = true;
          campainha.notify_all();
          campainha.wait_for(chave, 2s, [&] { return primeira_corrida_liberada; });
        }
        return static_cast<std::size_t>(numero_da_corrida * 10);
      });
  {
    std::unique_lock<std::mutex> chave(tranca);
    REQUIRE(campainha.wait_for(chave, 2s, [&] { return primeira_corrida_entrou; }));
  }
  CHECK_FALSE(trabalhador.concluiu());
  {
    std::unique_lock<std::mutex> tentativa(trabalhador.tranca_do_acervo(), std::try_to_lock);
    CHECK_FALSE(tentativa.owns_lock());
  }
  for (int indice_do_pedido = 0; indice_do_pedido < 10; ++indice_do_pedido) trabalhador.pede();
  {
    std::lock_guard<std::mutex> chave(tranca);
    primeira_corrida_liberada = true;
  }
  campainha.notify_all();
  REQUIRE(espera_ate([&] { return trabalhador.contagem.geracao() == 2; }));
  trabalhador.encerra();
  CHECK(corridas.load() == 2);
  CHECK(trabalhador.acervo_novo.load());
  std::vector<std::size_t> contagens;
  REQUIRE(trabalhador.contagem.colhe(&contagens, nullptr));
  REQUIRE(contagens.size() == 1);
  CHECK(contagens.front() == 20);
}

TEST_CASE("varredura publica falha e pode reconstruir em pedido seguinte") {
  using namespace mysong;
  std::atomic<int> corridas{0};
  aplicacao::TrabalhadorDaVarredura trabalhador({}, {}, nullptr,
      [&](const std::atomic_bool&) -> std::size_t {
        if (++corridas == 1) throw std::runtime_error("falha do indice");
        return 42;
      });
  std::string recado;
  REQUIRE(espera_ate([&] { return trabalhador.avisos.colhe(nullptr, &recado); }));
  CHECK(recado == "a varredura falhou inesperadamente");
  trabalhador.pede();
  REQUIRE(espera_ate([&] { return trabalhador.contagem.geracao() == 1; }));
  trabalhador.encerra();
  CHECK(corridas.load() == 2);
  CHECK(trabalhador.concluiu());
}

TEST_CASE("encerrar varredura abandona corrida sem publicar indice incompleto") {
  using namespace mysong;
  std::atomic_bool corrida_entrou{false};
  std::atomic_bool viu_cancelamento{false};
  aplicacao::TrabalhadorDaVarredura trabalhador({}, {}, nullptr,
      [&](const std::atomic_bool& encerrando) -> std::size_t {
        corrida_entrou.store(true);
        espera_ate([&] { return encerrando.load(); });
        viu_cancelamento.store(encerrando.load());
        return 42;
      });
  REQUIRE(espera_ate([&] { return corrida_entrou.load(); }));
  trabalhador.encerra();
  CHECK(viu_cancelamento.load());
  CHECK(trabalhador.contagem.geracao() == 0);
  CHECK_FALSE(trabalhador.acervo_novo.load());
  trabalhador.pede();
  trabalhador.encerra();
}

TEST_CASE("cadencia pulsa sem tela e encerramento acorda espera longa") {
  using namespace mysong;
  std::atomic<int> batidas{0};
  aplicacao::CadenciaDosServicos relogio([&] { ++batidas; }, 30s);
  REQUIRE(espera_ate([&] { return batidas.load() == 1; }));
  const auto inicio_do_encerramento = std::chrono::steady_clock::now();
  relogio.encerra();
  CHECK(std::chrono::steady_clock::now() - inicio_do_encerramento < 2s);
  CHECK(batidas.load() == 1);
  relogio.encerra();
}
