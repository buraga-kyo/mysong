#include "aplicacao/servicos.hpp"
#include "api/socket.hpp"
#include <iostream>

namespace mysong::aplicacao {

ServicosDaAplicacao::ServicosDaAplicacao(
    const mysong::nucleo::Ajustes& ajustes,
    const std::filesystem::path& caminho_do_banco,
    const std::filesystem::path& caminho_das_listas,
    const std::filesystem::path& caminho_do_soquete_de_video) {
  retomar_sessao_ = ajustes.retomar_sessao.valor;
  if (!caminho_do_banco.empty()) arquivo_da_sessao_ = caminho_do_banco.parent_path() / "sessao.json";
  const std::filesystem::path acervo = ajustes.acervo.valor;
  std::string razao_do_motor;
  std::error_code erro_da_pasta;
  std::filesystem::create_directories(acervo, erro_da_pasta);
  if (erro_da_pasta) {
    erro_fatal = "não foi possível abrir a biblioteca: " + erro_da_pasta.message();
    return;
  }

  std::optional<mysong::nucleo::MotorMpv> motor_aberto = mysong::nucleo::MotorMpv::abrir(&razao_do_motor);
  if (!motor_aberto) {
    erro_fatal = "a machina de som não abriu: " + razao_do_motor;
    return;
  }
  motor.emplace(std::move(*motor_aberto));

  tocador = std::make_unique<mysong::nucleo::Tocador>(*motor);
  tocador->volume(ajustes.volume.valor);

  if (analisador.vivo()) {
    tocador->observa(analisador);
  } else {
    std::cerr << "mysong: sem espectro: " << analisador.razao() << "\n";
  }

  livraria = std::make_unique<mysong::nucleo::Biblioteca>(caminho_do_banco);
  roleiro = std::make_unique<mysong::nucleo::Roleiro>(caminho_das_listas, acervo);
  if (!roleiro->erro().empty()) std::cerr << "mysong: " << roleiro->erro() << "\n";
  projector = std::make_unique<mysong::nucleo::Projector>(caminho_do_soquete_de_video);

  acoes = std::make_unique<AcoesDeReproducao>(*tocador, projector.get());
  gostos = std::make_unique<nucleo::GostosDoUsuario>(caminho_do_banco.parent_path() / "gostos.sqlite3");
  if (!gostos->erro().empty()) std::cerr << "mysong: " << gostos->erro() << "\n";
  nucleo::GanhosDoEqualizador ganhos_guardados{};
  const auto equalizador_guardado = gostos->preferencia("equalizador");
  if (!equalizador_guardado.empty()) {
    if (!nucleo::le_ganhos(equalizador_guardado, &ganhos_guardados) || !acoes->equalizar(ganhos_guardados))
      std::cerr << "mysong: não foi possível recuperar o equalizador; vale a curva plana\n";
  }
  mpris = std::make_unique<mysong::api::CasaDoMpris>(*tocador, acoes.get());
  if (!mpris->viva()) {
    std::cerr << "mysong: sem MPRIS: " << mpris->razao() << "\n";
  }


  estaleiro = std::make_unique<mysong::nucleo::Estaleiro>(
      ajustes.baixas_simultaneas.valor,
      [acervo](const mysong::nucleo::Pedido& pedido, std::filesystem::path* caminho_do_arquivo_baixado) {
        return mysong::nucleo::baixa(acervo, pedido, caminho_do_arquivo_baixado);
      });

  std::string razao_do_socket;
  arredores = std::make_unique<mysong::api::Arredores>(mysong::api::Arredores{livraria.get(), estaleiro.get(), acoes.get()});

  std::optional<mysong::api::Servidor> servidor_aberto = mysong::api::Servidor::abrir(
      *tocador, mysong::api::caminho_padrao_do_socket(), &razao_do_socket, *arredores);
  if (!servidor_aberto) {
    std::cerr << "mysong: sem socket de commando: " << razao_do_socket << "\n";
  } else {
    servidor.emplace(std::move(*servidor_aberto));
  }
  // O banco das escutas possui vida propria do índice reconstruível. A busca
  // dos metadados empresta a bibliotheca d'esta casa; por isso as escutas são
  // declaradas depois d'ella e desfeitas antes d'ella.
  escutas = std::make_unique<mysong::nucleo::EstatisticasDeEscuta>(
      caminho_do_banco.parent_path() / "escutas.sqlite3",
      [this](const std::string& caminho_da_faixa) {
        mysong::nucleo::Faixa faixa_encontrada;
        livraria->acha_por_caminho(caminho_da_faixa, faixa_encontrada);
        return faixa_encontrada;
      });
  varredura = std::make_unique<TrabalhadorDaVarredura>(caminho_do_banco, acervo, estaleiro.get());
  busca = std::make_unique<TrabalhadorDaBusca>();
  catalogo = std::make_unique<TrabalhadorDoCatalogo>();
  playlist = std::make_unique<TrabalhadorDaPlaylist>();

}

// O TOCADOR anda primeiro: as escutas precisam do retracto DEPOIS de bombear
// os avisos do motor, para registrar a faixa que de facto ficou em curso.
// O socket vem depois d'essa observação, como vinha na janella: uma ordem
// recebida agora será observada pelas escutas na batida seguinte.
// A noticia de baixa consome-se antes de pulsar os observadores de audio.
// Nada d'isto depende de foco ou animação: adormecer o desenho não para som.
bool ServicosDaAplicacao::pulsa() {
  // O arranque recusado não tem serviços completos. A guarda permite que um
  // diagnostico interrogue a casa sem desreferenciar os recursos que faltam.
  if (erro_fatal) return false;
  tocador->pulsa();
  escutas->observa(tocador->retracto());
  if (servidor) servidor->pulsa();
  const bool houve_baixa_concluida = estaleiro->colheu();
  analisador.pulsa();
  mpris->pulsa();
  return houve_baixa_concluida;
}

bool ServicosDaAplicacao::salva_escutas() {
  return escutas && escutas->salva();
}

void ServicosDaAplicacao::prepara_reproducao(const std::vector<std::string>& argumentos) {
  std::string razao;
  if (!aplicacao::prepara_reproducao(*tocador, argumentos, arquivo_da_sessao_,
                                    retomar_sessao_ && !arquivo_da_sessao_.empty(), &razao))
    std::cerr << "mysong: " << (razao.empty() ? "não foi possível preparar a reprodução" : razao) << "\n";
}
bool ServicosDaAplicacao::salva_sessao() {
  if (!retomar_sessao_ || arquivo_da_sessao_.empty() || erro_fatal) return true;
  auto estado = tocador->sessao();
  // Abrir sem tocar, ou rejeitar arquivo corrompido, não deve apagar uma sessão
  // anterior. Tambem preserva montagens temporariamente ausentes.
  if (estado.fila.faixas.empty()) return true;
  std::string razao;
  const bool gravou = grava_sessao(arquivo_da_sessao_, std::move(estado), &razao);
  if (!gravou) std::cerr << "mysong: não foi possível salvar a sessão: " << razao << "\n";
  return gravou;
}

ServicosDaAplicacao::~ServicosDaAplicacao() { encerra_batidas(); }
void ServicosDaAplicacao::inicia_batidas() {
  if (erro_fatal || cadencia_) return;
  cadencia_ = std::make_unique<CadenciaDosServicos>([this] {
    if (pulsa()) varredura->pede();
  });
}
void ServicosDaAplicacao::encerra_batidas() { cadencia_.reset(); }
}
