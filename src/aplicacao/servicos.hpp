#pragma once
#include "nucleo/ajustes.hpp"
#include "nucleo/gostos.hpp"
#include "aplicacao/cadencia.hpp"
#include "aplicacao/sessao.hpp"
#include "aplicacao/acoes_de_reproducao.hpp"
#include "aplicacao/varredura.hpp"
#include "aplicacao/busca_na_rede.hpp"
#include "aplicacao/catalogo.hpp"
#include "aplicacao/playlist.hpp"
#include "nucleo/motor.hpp"
#include "nucleo/tocador.hpp"
#include "nucleo/analisador.hpp"
#include "api/mpris.hpp"
#include "api/socket.hpp"
#include "nucleo/biblioteca.hpp"
#include "nucleo/rol.hpp"
#include "nucleo/video.hpp"
#include "nucleo/escutas.hpp"
#include "nucleo/estaleiro.hpp"
#include "api/protocolo.hpp"
#include <memory>
#include <optional>
#include <string>
#include <filesystem>

namespace mysong::aplicacao {

// TRACTADO DA CONDUCÇÃO DOS SERVIÇOS.
// Esta casa reúne os recursos que continuam a trabalhar entre dous desenhos.
// DOMÍNIO: ajustes e caminhos já resolvidos pelo arranque do programma.
// CONTRA-DOMÍNIO: serviços vivos, ou erro_fatal com a razão de não os erguer.
// INVARIANTE: terminal, navegador e quadro algum pertencem a esta casa.
//
// A ordem dos membros é tambem ordem de vida: C++ desfaz de baixo para cima.
// O socket e as escutas largam as referencias antes de a bibliotheca morrer;
// o tocador larga o motor antes de o motor fechar a machina de som.
// Quem chama pulsa deve esperar essa chamada acabar antes de destruir a casa.
// inicia_batidas abre a cadencia propria; encerra_batidas espera antes de desfazer.
struct ServicosDaAplicacao {
  std::optional<std::string> erro_fatal;
  std::optional<mysong::nucleo::MotorMpv> motor;
  std::unique_ptr<mysong::nucleo::Tocador> tocador;
  mysong::nucleo::Analisador analisador;
  std::unique_ptr<mysong::nucleo::Biblioteca> livraria;
  std::unique_ptr<mysong::nucleo::Roleiro> roleiro;
  std::unique_ptr<mysong::nucleo::Projector> projector;
  std::unique_ptr<AcoesDeReproducao> acoes;
  std::unique_ptr<nucleo::GostosDoUsuario> gostos;
  std::unique_ptr<mysong::api::CasaDoMpris> mpris;
  std::unique_ptr<mysong::nucleo::Estaleiro> estaleiro;
  std::optional<mysong::api::Servidor> servidor;
  std::unique_ptr<mysong::api::Arredores> arredores;
  std::unique_ptr<mysong::nucleo::EstatisticasDeEscuta> escutas;

  // Os trabalhadores morrem antes dos serviços que tomam emprestados.
  std::unique_ptr<TrabalhadorDaVarredura> varredura;
  std::unique_ptr<TrabalhadorDaBusca> busca;
  std::unique_ptr<TrabalhadorDoCatalogo> catalogo;
  std::unique_ptr<TrabalhadorDaPlaylist> playlist;

  // Uma batida completa. Verdadeiro consome a noticia de baixa concluida,
  // que a cadencia converte em pedido de varredura. Só se chama manualmente
  // quando a cadencia está parada: socket e MPRIS têm um unico fio de serviço.
  bool pulsa();
  // Idempotente enquanto activa. A cadencia não depende de foco, quadro ou
  // navegação. Quem encerra espera a batida activa antes de salvar as escutas.
  void inicia_batidas();
  void encerra_batidas();
  ~ServicosDaAplicacao();

  // Chama-se depois de esperar o fio das batidas. Grava as escutas pendentes;
  // falso conserva o significado de falha da gravação dado pelo proprio banco.
  bool salva_escutas();
  void prepara_reproducao(const std::vector<std::string>& argumentos);
  bool salva_sessao();

  explicit ServicosDaAplicacao(
      const mysong::nucleo::Ajustes& ajustes,
      const std::filesystem::path& caminho_do_banco,
      const std::filesystem::path& caminho_das_listas,
      const std::filesystem::path& caminho_do_soquete_de_video);
 private:
  std::filesystem::path arquivo_da_sessao_;
  bool retomar_sessao_ = true;
  // Ultimo membro: o relogio termina antes de qualquer recurso observado.
  std::unique_ptr<CadenciaDosServicos> cadencia_;
};

} // namespace mysong::aplicacao