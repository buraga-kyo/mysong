// ══════════════════════════════════════════════════════════════════════════
//   TRACTADO DA JANELLA, src/tui/janella.cpp
// ══════════════════════════════════════════════════════════════════════════
// A porta do programa. Sonda os requisitos ANTES de tudo, e sómente depois
// decide: havendo impedimento, pinta a tela dos requisitos e sahe; havendo
// sómente aviso, escreve-o e ergue o tocador; não havendo falta, ergue o
// tocador e nada mais apparece. É o ÚNICO modulo do reino que possue main(), de
// sorte que a bateria de provas, que traz o seu proprio main, jamais colida.
//
// DOMÍNIO ......... os argumentos da linha de commando, o estado do systema tal
//                   como a sonda o colhe, e as teclas que o terminal entrega.
// CONTRA-DOMÍNIO .. o status de sahida: ZERO abrindo o tocador ou correndo o
//                   diagnostico sem impedimento; differente de zero havendo
//                   impedimento, e tambem no diagnostico que o encontre.
// INVARIANTE ...... havendo impedimento, o tocador NÃO se ergue, nem por um
//                   quadro: a funcção da recusa não chama a do tocador, e a
//                   garantia é estructural e não de vigilancia. Sem terminal,
//                   tela alguma se ergue: o texto vae ao stderr.
// Q.E.D. .......... a sonda correndo antes do FTXUI, quem roda numa machina crua
//                   lê o que falta e o remedio, em vez de ver quadrículo vazio
//                   e adivinhar; e a decisão de abrir depende de UM predicado
//                   só, ha_impedimento(), que a bateria prova por dublê.
// ══════════════════════════════════════════════════════════════════════════
#include <utility>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <optional>
#include <unordered_set>
#include <limits>
#include <thread>
#include <vector>
#include <string>

#include <unistd.h>

#include <curl/curl.h>
#include <stdexcept>

#include <ftxui/component/component.hpp>
#include <ftxui/component/screen_interactive.hpp>
#include <ftxui/screen/string.hpp>
#include <ftxui/screen/terminal.hpp>
#include <ftxui/dom/elements.hpp>

#include <algorithm>

#include "api/mpris.hpp"
#include "api/socket.hpp"

#include "nucleo/ajustes.hpp"
#include "nucleo/pastas.hpp"
#include "nucleo/renomeacao.hpp"
#include "nucleo/analisador.hpp"
#include "nucleo/caa.hpp"
#include "nucleo/capa.hpp"
#include "nucleo/catalogo.hpp"
#include "nucleo/estaleiro.hpp"
#include "tui/baixas.hpp"
#include "tui/onda.hpp"
#include "nucleo/aquisicao.hpp"
#include "nucleo/fila.hpp"
#include "nucleo/letra.hpp"
#include "nucleo/lixeira.hpp"
#include "nucleo/letreiro.hpp"
#include "nucleo/lousa.hpp"
#include "nucleo/sessao_do_terminal.hpp"
#include "nucleo/linha.hpp"
#include "nucleo/marca.hpp"
#include "nucleo/motor.hpp"
#include "nucleo/rol.hpp"
#include "nucleo/video.hpp"
#include "nucleo/tocador.hpp"
#include "nucleo/varredura.hpp"
#include "nucleo/sonda.hpp"
#include "tui/cabecalho.hpp"
#include "tui/campainha.hpp"
#include "tui/commando.hpp"
#include "tui/correio.hpp"
#include "tui/novidades.hpp"
#include "tui/miniaturas.hpp"
#include "tui/escutas.hpp"
#include "tui/prioridades.hpp"
#include "tui/visualizacoes.hpp"
#include "tui/recursos.hpp"
#include "tui/catalogo_de_comandos.hpp"
#include "tui/separacao.hpp"
#include "tui/mp3.hpp"
#include "tui/redimensionamento.hpp"
#include "tui/apresentacao_das_imagens.hpp"
#include "tui/carregamento.hpp"
#include "tui/dinamica_do_espectro.hpp"
#include "tui/estado_da_janella.hpp"
#include "tui/espectro.hpp"
#include "tui/foco.hpp"
#include "tui/geometria_da_janella.hpp"
#include "tui/letra_viva.hpp"
#include "nucleo/onda.hpp"
#include "tui/ajuda.hpp"
#include "tui/menu_contexto.hpp"
#include "tui/navegador.hpp"
#include "tui/prompt.hpp"
#include "tui/rato.hpp"
#include "tui/sala.hpp"
#include "tui/tabella.hpp"
#include "tui/tela_requisitos.hpp"
#include "tui/transporte.hpp"
#include "aplicacao/servicos.hpp"
#include "aplicacao/busca_na_rede.hpp"
#include "aplicacao/catalogo.hpp"
#include "aplicacao/playlist.hpp"
#include "aplicacao/varredura.hpp"
#include "tui/vigilia.hpp"

namespace api = mysong::api;
namespace nucleo = mysong::nucleo;
namespace tui = mysong::tui;

namespace {

// caminho_do_indice, `$XDG_DATA_HOME/mysong/indice.sqlite3`, e sem elle
// `~/.local/share/...`. Cria-se o directorio com modo 0700, como no precedente
// do agenda_index.py: o que o operador escuta é dado d'elle, e não do mundo.
std::filesystem::path caminho_do_indice() {
  const char* dados = std::getenv("XDG_DATA_HOME");
  std::filesystem::path raiz;
  if (dados != nullptr && dados[0] != '\0') {
    raiz = std::filesystem::path(dados);
  } else {
    const char* casa = std::getenv("HOME");
    if (casa == nullptr) return {};
    raiz = std::filesystem::path(casa) / ".local" / "share";
  }
  const std::filesystem::path pasta = raiz / "mysong";
  std::error_code erro;
  std::filesystem::create_directories(pasta, erro);
  std::filesystem::permissions(pasta, std::filesystem::perms::owner_all,
                               std::filesystem::perm_options::replace, erro);
  return pasta / "indice.sqlite3";
}

// caminho_das_listas, `rol.sqlite3` ao lado do índice, e NÃO dentro d'elle: o
// índice é reconstruido a cada varredura por temporario e rename, e taboa de lista
// lá dentro sahiria com a varredura.
std::filesystem::path caminho_das_listas(const std::filesystem::path& indice) {
  if (indice.empty()) return {};
  return indice.parent_path() / "rol.sqlite3";
}

// raiz_do_soquete, onde o soquete de commando da janella do video mora.
// `$XDG_RUNTIME_DIR` primeiro, que é o logar que o systema apaga ao fim da sessão;
// `/tmp` sem elle, que soquete tem de morar em algum logar e recusar abrir video
// por falta de directorio de tempo seria recusa que ninguem entende.
std::filesystem::path raiz_do_soquete() {
  const char* posto = std::getenv("XDG_RUNTIME_DIR");
  if (posto != nullptr && posto[0] != '\0') return std::filesystem::path(posto);
  return std::filesystem::path("/tmp");
}

// QUANTOS achados a busca na rede pede. Quinze: cabe n'uma tabella de terminal sem
// rolar muito, e o `--flat-playlist` faz d'isso uma sonda de rede só.

// assignatura_do_visivel, uma cadeia barata que resume TUDO o que a tela mostra. O fio do
// relogio sómente pede repintura quando ella muda.
//
// Sem isto, medido n'um pty de quarenta por cento e vinte: cento e trinta e oito KiB por
// segundo com a fila VAZIA e nada a tocar. São sete KiB por quadro a vinte quadros por
// segundo, a tela inteira, repintada porque o relogio bateu.
//
// Em tmux, quadros de um painel inativo também reposicionam o cursor e
// restauram os modos do mouse do cliente. Para manter a animação sem expor
// estados intermediários, o terminal externo precisa da capacidade Sync
// habilitada no tmux (ver README). Suspender por foco apenas mascara o problema.
//
// A posição entra em SEGUNDOS inteiros, e não em decimos: a barra e o relogio mostram
// segundos, e a fracção mudaria a assignatura sem mudar um pixel.
// O que ella NÃO olha, e por que. A secção, o eleito, a trilha, o termo, o modo de
// digitar e o recado da rede mudam SÓMENTE em resposta a tecla, e o FTXUI repinta
// depois de toda tecla tratada, por construcção: o `RunOnce` d'elle chama `Draw`
// sempre que executou tarefa. Postos aqui, esse estado seria LIDO d'este fio e MUTADO
// no fio da tela, e cadeia lida enquanto outro fio a muta não é engano benigno.
std::string assignatura_do_visivel(nucleo::Tocador& tocador,
                                   const std::string& recado, bool mostra_letra,
                                   bool varrida, unsigned long geracao,
                                   bool video) {
  // O instante sahe de UMA tomada da tranca do tocador (issue #50): cada
  // campo do mesmo momento, e a faixa já copiada, sem vista crua da fila.
  const nucleo::Retracto agora = tocador.retracto();
  std::string marca;
  marca.reserve(128);
  marca += std::to_string(static_cast<int>(agora.estado));
  marca += ':';
  marca += std::to_string(static_cast<long>(agora.posicao));
  marca += ':';
  marca += std::to_string(static_cast<long>(agora.duracao));
  marca += ':';
  marca += std::to_string(agora.volume);
  marca += ':';
  marca += std::to_string(agora.tamanho);
  marca += ":prioridades:" + std::to_string(agora.revisao_das_prioridades);
  marca += ':';
  // Os DOUS MODOS (issue #62). Sem elles aqui, teclar `z` com a musica pausada
  // mudava o modo e a fita ficava como estava até o operador carregar n'outra
  // tecla por acaso: é o defeito que a issue #49 já apanhou uma vez n'esta Casa.
  marca += agora.embaralhado ? 'E' : '.';
  marca += static_cast<char>('0' + static_cast<int>(agora.repeticao));
  marca += ':';
  marca += agora.faixa ? *agora.faixa : "";
  marca += ':';
  // As bandas entram SEMPRE, desde a issue #109. Até ella, a letra tomava o logar
  // do espectro e o painel da letra pagava a animação que não mostrava; agora a
  // letra mora POR CIMA do espectro, e o espectro está sempre á vista. É tambem
  // por estas bandas que o rio anda entre um segundo e o seguinte: a posição
  // entra na marca em segundos inteiros, e sem ellas o rio subiria aos saltos.
  for (const float banda : tocador.bandas())
    marca += static_cast<char>(
        static_cast<int>((banda < 0.0f ? 0.0f : (banda > 1.0f ? 1.0f : banda)) *
                         99.0f) + 32);
  marca += ':';
  marca += recado;
  marca += mostra_letra ? 'L' : 'e';
  marca += varrida ? 'v' : '.';
  // A GERAÇÃO do correio. Sem ella, achado que chegasse com a tela quieta não pediria
  // repintura alguma, e o fio da tela nunca colheria o recado: a busca respondia, e
  // nada apparecia até o operador carregar n'uma tecla por acaso.
  marca += ':';
  marca += std::to_string(geracao);
  // A janella do video acaba POR SI quando a faixa acaba, ou quando o operador a
  // fecha com o rato. Nenhuma d'essas duas cousas é tecla, donde sem esta linha a
  // trilha continuaria a dizer «video: tal» depois de a janella se ter ido.
  marca += video ? 'V' : '.';
  return marca;
}

// retracto_do, colhe o instante do tocador n'uma cópia. O nucleo colhe o seu
// proprio retracto de UMA tomada da tranca (issue #50); aqui só se veste a
// tela por cima d'elle.
tui::Retracto retracto_do(nucleo::Tocador& tocador,
                          nucleo::Projector& projector) {
  tui::Retracto retracto;
  // A janella entra no retracto, e não n'uma consulta á parte: a taboada das teclas
  // é funcção PURA do retracto, e o que ella não vê n'elle não pode governar.
  retracto.video = projector.rodando();
  retracto.video_pausada = projector.pausada();
  const nucleo::Retracto agora = tocador.retracto();
  retracto.estado = agora.estado;
  retracto.posicao = agora.posicao;
  retracto.duracao = agora.duracao;
  retracto.volume = agora.volume;
  retracto.mudo = agora.mudo;
  retracto.tamanho = agora.tamanho;
  retracto.embaralhado = agora.embaralhado;
  retracto.repeticao = agora.repeticao;
  if (agora.tamanho > 0) {
    retracto.indice = agora.indice;
    retracto.titulo = agora.faixa ? *agora.faixa : "";
  }
  return retracto;
}

// apaga_a_faixa, o arquivo á LIXEIRA, e a faixa fóra do índice e de todas as
// listas. As tres peças juntam-se aqui porque é aqui que as tres se têm na mão.
// Nada se desliga do disco: o que se apaga por engano volta pelo gerenciador.
std::string apaga_a_faixa(const std::string& caminho,
                          nucleo::Biblioteca& livraria,
                          nucleo::Roleiro& roleiro) {
  const nucleo::DaLixeira desfecho = nucleo::manda_a_lixeira(caminho);
  if (!desfecho.feita) return "não se apagou: " + desfecho.razao;
  livraria.esquece(caminho);
  roleiro.retira_de_todos(caminho);
  std::string recado = "«" + desfecho.nome + "» foi para a lixeira";
  if (desfecho.levou_a_letra) recado += ", com a letra";
  if (desfecho.copiada) recado += " (outro volume: copiada e apagada)";
  return recado;
}

// Mantém arquivo, índice, playlists e fila apontando para o mesmo nome.
std::string renomeia_a_faixa(const std::string& caminho,
                             const std::string& titulo,
                             nucleo::Biblioteca& livraria,
                             nucleo::Roleiro& roleiro, nucleo::Tocador& tocador,
                             nucleo::GostosDoUsuario& gostos) {
  const auto resultado = nucleo::renomeia_arquivo(caminho, titulo, livraria, roleiro);
  if (!resultado.feita) return "não se renomeou: " + resultado.razao;
  tocador.muda_caminho(caminho, resultado.caminho);
  nucleo::Faixa faixa_renomeada;
  livraria.acha_por_caminho(resultado.caminho, faixa_renomeada);
  faixa_renomeada.caminho = resultado.caminho;
  faixa_renomeada.titulo = resultado.titulo;
  if (!gostos.muda_caminho(caminho, faixa_renomeada))
    return "Arquivo renomeado, mas não foi possível atualizar as favoritas.";
  return "agora chama-se «" + resultado.titulo + "»";
}

// cumprir, a ordem em chamada. O `switch` é exhaustivo de proposito: verbo novo
// na taboada acende aviso do compilador aqui, e não passa calado.
// O ROTEAMENTO das ordens de transporte. Havendo janella de video de pé, é ELLA
// que pausa, retoma, busca e muda de volume: o motor de audio está calado, e mandar
// a ordem a quem está calado seria a tecla não fazer nada. Sem janella, vae ao
// motor, que é o caminho de sempre.
void cumprir(const tui::Ordem& ordem, mysong::aplicacao::AcoesDeReproducao& acoes, std::atomic<bool>& sahir,
             tui::Vigilia& vigilia) {
  switch (ordem.verbo) {
    case tui::Verbo::Nada: break;
    case tui::Verbo::Pausar: acoes.pausar(); break;
    case tui::Verbo::Retomar: acoes.retomar(); break;
    case tui::Verbo::Proxima: acoes.proxima(); break;
    case tui::Verbo::Anterior: acoes.anterior(); break;
    case tui::Verbo::Buscar: acoes.buscar(ordem.alvo, ordem.relativo); break;
    case tui::Verbo::Volume: acoes.volume(static_cast<int>(ordem.alvo)); break;
    case tui::Verbo::Sahir: sahir.store(true); break;
    // Os DOUS MODOS (issue #62). Alternar e ciclar são punhos do tocador, e não
    // «ler o retracto e depois escrever»: entre a leitura e a escripta caberia o
    // socket ou o barramento, e a tecla assentaria o contrario do que se viu.
    case tui::Verbo::Embaralhar: acoes.alterna_embaralhar(); break;
    case tui::Verbo::Repetir: acoes.cicla_repetir(); break;
    case tui::Verbo::Anima: vigilia.alterna_trava(); break;
    // O MUDO (issue #106) cala o MOTOR de audio, e não a janella do video: essa
    // tem o volume d'ella pelo soquete, e calá-la sem lh'o dizer deixaria o
    // segundo F9 a devolver um volume que ella nunca teve.
    case tui::Verbo::Mudo: acoes.alterna_mudo(); break;
    // Os verbos da navegação não passam por aqui: quem os cumpre é o navegador,
    // e elle não é do tocador. Ficam nomeados um a um para que o `switch`
    // continue exhaustivo, e para que verbo novo acenda aviso e não silencio.
    case tui::Verbo::Desce:
    case tui::Verbo::Sobe:
    case tui::Verbo::AoPrincipio:
    case tui::Verbo::AoFim:
    case tui::Verbo::Entra:
    case tui::Verbo::Volta:
    case tui::Verbo::AbreBusca:
    case tui::Verbo::Varre:
    case tui::Verbo::AbreBaixa:
    case tui::Verbo::TrocaLetra:
    case tui::Verbo::AbreProcura:
    case tui::Verbo::AbreRois:
    case tui::Verbo::CriaRol:
    case tui::Verbo::RenomeiaRol:
    case tui::Verbo::ApagaRol:
    case tui::Verbo::JuntaAoRol:
    case tui::Verbo::RetiraDoRol:
    case tui::Verbo::SobeNoRol:
    case tui::Verbo::DesceNoRol:
    case tui::Verbo::AbreVideo:
    case tui::Verbo::AbreCatalogo:
    case tui::Verbo::BaixaTudo:
    case tui::Verbo::TrocaFonte:
    case tui::Verbo::RenomeiaFaixa:
    case tui::Verbo::ApagaFaixa:
    case tui::Verbo::Ajuda:
    case tui::Verbo::TocarASeguir:
    case tui::Verbo::AbrePrioridades:
    case tui::Verbo::AbreVisualizacoes:
    case tui::Verbo::AbreEqualizador:
    case tui::Verbo::AlternaFavorita:
    case tui::Verbo::AbreFavoritas:
    case tui::Verbo::AbrePaleta:
      break;
  }
}

// A CADENCIA do relogio. Cincoenta milesimos, que são vinte quadros por segundo:
// o bastante para a barra andar sem salto visivel, e longe do sessenta que faz a
// fita tremer por diff de buffer. O risco do tremor está declarado no plano, e
// esta é a primeira defesa contra elle.
constexpr int MILESIMOS_DO_QUADRO = 50;

// encommenda_do_catalogo, o Pedido que uma faixa do catalogo dá. A URL vae VAZIA de
// proposito: é isso que manda a aquisição buscar o audio por si e casá-lo pela
// duração. E as etiquetas vêm todas do CATALOGO, que é a razão de esta tarefa
// existir: o metadado do YouTube põe o nome do canal por artista.
//
// O ALBUM é o nome da LISTA, e fica declarado por que: a pagina publica de embutir
// não publica album algum, e o disco de onde a faixa sahiu o Spotify não dá sem chave
// nem conta. Nome de lista por album é o melhor que ha sem quebrar a fronteira.
nucleo::Pedido encommenda_do_catalogo(const nucleo::FaixaDoCatalogo& faixa,
                                      const std::string& lista) {
  nucleo::Pedido pedido;
  pedido.artista = faixa.artista;
  pedido.album = lista;
  pedido.titulo = faixa.titulo;
  pedido.numero = faixa.numero;
  // O id do track vae junto (issue #57): é por elle que o MusicBrainz acha a
  // gravação exacta, e o album e o numero acima viram canonicos quando ella casa.
  pedido.id_spotify = faixa.id_do_track;
  // Milesimos a segundos, arredondando ao mais proximo: truncar perderia meio segundo
  // em cada faixa, e a tolerancia do casamento é de doze.
  pedido.duracao = (faixa.duracao_ms + 500) / 1000;
  // A FONTE estampa-se (issue #56): pedido sem URL busca na fonte d'elle, e a do
  // catalogo é o Spotify, que no nucleo mapeia para o ytsearch de sempre.
  pedido.fonte = nucleo::Fonte::Spotify;
  return pedido;
}

// erguer_tocador apresenta os serviços: o arranque dos recursos, os pedidos de
// fundo e a cadencia d'elles pertencem á applicação. Esta funcção ainda possui
// terminal, navegador e animação, que são as peças que precisam de uma tela.
int erguer_tocador(const std::vector<std::string>& faixas,
                   const nucleo::Ajustes& ajustes) {
  std::filesystem::path banco = caminho_do_indice();
  std::filesystem::path listas = caminho_das_listas(banco);
  std::filesystem::path soquete = raiz_do_soquete();

  mysong::aplicacao::ServicosDaAplicacao servicos(ajustes, banco, listas, soquete);
  if (servicos.erro_fatal) {
    std::cerr << "mysong: " << *servicos.erro_fatal << "\n";
    return 1;
  }

  nucleo::Tocador& tocador = *servicos.tocador;
  auto& acoes = *servicos.acoes;
  nucleo::Biblioteca& livraria = *servicos.livraria;
  nucleo::Roleiro& roleiro = *servicos.roleiro;
  nucleo::Projector& projector = *servicos.projector;
  // O navegador pertence á tela: empresta os serviços, mas a conducção dos
  // serviços não conhece secção eleita, cursor nem qualquer peça do FTXUI.
  auto& gostos = *servicos.gostos;
  tui::Navegador navegador(livraria, &roleiro, &gostos, true);
  nucleo::Estaleiro& estaleiro = *servicos.estaleiro;

  nucleo::EstatisticasDeEscuta& escutas = *servicos.escutas;
  tui::PainelDeEscutas painel_das_escutas;
  tui::PainelDasPrioridades painel_das_prioridades;
  tui::PainelDeRecursos painel_de_recursos;
  auto modo_visual = tui::modo_visual_de(gostos.preferencia("visualizacao", "barras"))
      .value_or(tui::ModoVisual::Barras);
  std::optional<ftxui::Event> comando_da_paleta;
  nucleo::SeparadorDeAudio separador;
  tui::PainelDeSeparacao painel_das_partes;

  // Argumentos têm precedencia; sem elles a applicação recupera a sessão
  // pausada sem carregar audio. A tela apenas apresenta o retracto resultante.
  servicos.prepara_reproducao(faixas);

  auto& trabalhador_da_varredura = *servicos.varredura;
  auto& acervo_novo = trabalhador_da_varredura.acervo_novo;
  auto& tranca_do_acervo = trabalhador_da_varredura.tranca_do_acervo();
  auto& correio_da_contagem = trabalhador_da_varredura.contagem;
  auto& correio_da_varredura = trabalhador_da_varredura.avisos;
  auto& correio_da_indexacao = trabalhador_da_varredura.indexacao;
  std::size_t total_do_acervo = livraria.total();

  // A busca possui seu fio e copia seus pedidos. Termo e fonte abaixo são
  // lembrança da interface; o trabalhador jamais lhes toma referencia.
  auto& trabalhador_da_busca = *servicos.busca;
  auto& correio = trabalhador_da_busca.correio();
  std::string termo_da_rede;
  nucleo::Fonte fonte_da_busca = ajustes.fonte_da_busca.valor;

  // O trabalhador possui fio e pedido; só o fio da tela colhe o catalogo.
  auto& trabalhador_do_catalogo = *servicos.catalogo;
  auto& correio_do_catalogo = trabalhador_do_catalogo.correio();
  // Só a interface lê e escreve esta intenção. Cada pedido de catalogo a
  // substitue, assim importar para conferir não herda baixa de pedido antigo.
  bool baixar_catalogo_ao_chegar = false;
  auto& trabalhador_da_playlist = *servicos.playlist;
  auto& correio_da_playlist = trabalhador_da_playlist.correio();
  bool baixa_playlist_ao_chegar = false;

  auto tela = ftxui::ScreenInteractive::Fullscreen();
  // O RATO PEDE-SE Á MÃO (issue #95), e o rastreio do FTXUI fica desligado. Não é
  // desconfiança: elle liga QUATRO modos de uma vez, e um d'elles é o `ESC[?1003h`,
  // que manda uma sequencia de escape a cada MEXIDA do rato, ainda que ninguem
  // carregue em botão algum. Dentro de tmux essas sequencias vazam, e o que o
  // operador vê é o teclado a cuspir lixo e a comer teclas. Medido no FTXUI v7.0.3,
  // em `app.cpp`: com o rastreio ligado sahem o 1000, o 1003, o 1015 e o 1006.
  //
  // D'esses quatro esta Casa consome DOUS: o 1000, que manda o botão a descer e a
  // subir, e o 1006, que os manda no formato SGR, de coordenada sem o tecto de
  // duzentas e vinte e tres collunhas do formato velho. Ligam-se abaixo, ao lado do
  // modo do foco, e desfazem-se logo depois do laço.
  tela.TrackMouse(false);
  // Os modos do rato pertencem somente á aba que está activa. Se ficam ligados
  // durante a troca de aba, o emulador pode mudar o ponteiro e o tmux entrega
  // movimento ao painel que o operador está usando.
  const auto alterna_rastreamento_do_rato = [&](bool ligado) {
    std::cout << (ligado ? "\x1b[?1000h\x1b[?1002h\x1b[?1006h"
                         : "\x1b[?1006l\x1b[?1002l\x1b[?1000l")
              << std::flush;
  };
  std::atomic<bool> sahir{false};
  // O MODO de digitar. Um enum, e não booleanos ao lado: dous booleanos
  // admittem o estado «ambos», que não existe. Mudou-se de casa na issue #79 e
  // vive agora em `tui::Modo`, que o TOPO da tela depende d'elle e o topo tem
  // de se provar, ao passo que a janella não se prova. O apelido fica para o
  // despacho de teclas continuar a dizer `Digita::Busca` sem mudar uma linha.
  using Digita = tui::Modo;
  Digita digita = Digita::Nada;
  // O titulo que a pergunta do apagar mostra. Guardado quando se pergunta: com
  // a pergunta de pé o relogio repinta vinte vezes por segundo, e perguntá-lo
  // ao índice no pintor seriam vinte consultas por segundo.
  std::string titulo_em_causa;
  std::string termo_em_curso;
  std::string url_a_decidir;
  // O aviso da rede vive SÓMENTE no fio da tela: quem o escreve é a colheita do
  // correio, que corre no pintor, e quem o lê é o pintor. Fio de fundo algum lhe
  // toca, e por isso elle não pede tranca.
std::string aviso_da_rede;
std::size_t pagina_das_baixas = 0;
  tui::AcompanhamentoDasBaixas acompanhamento_das_baixas;
  tui::CaixasDasBaixas caixas_das_baixas;
  // O estado que atravessa quadros mora n'um tipo visual, sem recurso externo.
  // As referencias conservam esta etapa pequena; o dono único já fica claro.
  tui::EstadoDaJanella estado;
  auto& primeira_linha = estado.primeira_linha;
  auto& caixas = estado.caixas;
  auto& foco = estado.foco;
  auto& menu = estado.menu;
  auto& ajuda = estado.ajuda;
  auto& arrasto = estado.arrasto;
  auto& assignatura_posta = estado.assignatura_posta;
  auto& chapa_posta = estado.chapa_posta;
  auto& caixa_da_ajuda = estado.caixa_da_ajuda;
  auto& letra = estado.letra;
  auto& letra_de_qual = estado.letra_de_qual;
  auto& ficha = estado.ficha;
  auto& onda_da_faixa = estado.onda_da_faixa;
  auto& mostra_letra = estado.mostra_letra;
  auto& geometria_anterior = estado.geometria_anterior;
  auto& reconciliador_da_capa = estado.reconciliador_da_capa;
  auto& dinamica_do_espectro = estado.dinamica_do_espectro;
  // O correio por onde a onda chega do fio de fundo: o recado é o caminho da
  // faixa, para que onda de faixa que já sahiu não assente na que entrou.
  tui::CorreioDe<nucleo::Onda> correio_da_onda;
  // Uma conversão por album e por tamanho; o sextante vem dos ajustes (#94).
  nucleo::Galeria galeria(nucleo::sextante_de(ajustes.capa_sextantes.valor));
  galeria.inicia_em_segundo_plano();
  // A LOUSA (issue #103) e o arquivario que a serve. Vivem n'esta pilha, ao
  // lado da Galeria: a lousa ergue o filho ao nascer e mata-o ao morrer, e é
  // por viver aqui que a sahida da tela leva a janella d'ella junto.
  nucleo::Lousa lousa(ajustes.lousa.valor);
  nucleo::Arquivario arquivario;
  tui::ReconciliadorDeMiniaturas miniaturas_da_pauta;
  // O LETREIRO (issue #108) vive ao lado d'ella, e pela mesma chave: a chapa
  // que elle rasteriza é a lousa quem a põe, e desligada ella não ha onde.
  nucleo::Letreiro letreiro(ajustes.lousa.valor);

  // Os fios de fundo são POSSUIDOS, e juntam-se antes de esta pilha se desfazer. Antes
  // corriam soltos por `detach()`, e o corpo d'elles referencia objectos d'esta pilha:
  // sahindo o programma primeiro, liam memoria morta. Fio solto que aponta para pilha
  // alheia não se justifica, e agora não ha nenhum.
  // A ultima assignatura do que se vê. Vazia de saida, para que o primeiro quadro sahia.
  std::string ultima_assignatura;
  // O espectro continua animado ao trocar de programa ou painel do tmux.
  // A tecla A ainda permite congelar a animação manualmente.
  tui::Vigilia vigilia(true);
  const char* painel_tmux = std::getenv("TMUX_PANE");
  nucleo::SessaoDoTerminal sessao_terminal(painel_tmux ? painel_tmux : "");
  sessao_terminal.pulsa();
  sessao_terminal.inicia();
  tui::Redimensionamento redimensionamento;
  tui::ApresentacaoDasImagens apresentacao_das_imagens;
  std::size_t cena_reexibida = 0;
  std::atomic<bool> repete_lousa{false};
  std::vector<std::thread> ao_fundo;
  // A BUSCA DA FONTE SPOTIFY, e é SYNCHRONA de proposito: o catalogo é local
  // (issue #13), rede alguma se toca, e responder no proprio quadro poupa o
  // correio. Sem catalogo importado a vista fica como está: trocá-la por vazia
  // apagaria achados uteis por um erro do fluxo, e não do termo. Corre no fio da
  // tela, que é o unico que toca o navegador.
  const auto busca_no_catalogo = [&](const std::string& termo) {
    if (navegador.faixas_do_catalogo().empty()) {
      aviso_da_rede = "importa uma lista do Spotify primeiro (I)";
      return;
    }
    std::vector<nucleo::Achado> achados = nucleo::achados_do_catalogo(
        {navegador.nome_do_catalogo(), navegador.faixas_do_catalogo()}, termo);
    const std::string recado =
        achados.empty() ? "nada se achou no catalogo"
                        : std::to_string(achados.size()) + " achados no catalogo";
    navegador.mostra_rede(std::move(achados));
    aviso_da_rede = recado;
  };

  const auto atualiza_correios = [&] {
    // O fio da interface aplica respostas antes de desenhar. Prompts e menus
    // adiam mudanças na navegação, preservando a seleção do operador.
    auto novidades = tui::colhe_novidades(
        {correio, correio_do_catalogo, correio_da_playlist,
         correio_da_contagem, correio_da_varredura, acervo_novo},
        tui::assenta_novidade(digita) && !menu.aberto && painel_de_recursos.tipo == tui::TipoDeRecurso::Fechado, fonte_da_busca);
    if (novidades.busca) {
      navegador.mostra_rede(std::move(novidades.busca->carga));
      aviso_da_rede = std::move(novidades.busca->recado);
    }
    // O CATALOGO chega pelo mesmo caminho, e no mesmo fio: mostra-se ANTES de se
    // baixar cousa alguma, que é o que a tarefa pede quando manda devolver a lista
    // para se conferir.
    if (novidades.catalogo) {
      auto& catalogos_recebidos = novidades.catalogo->carga;
      auto& recado_da_lista = novidades.catalogo->recado;
      if (!catalogos_recebidos.empty() && !catalogos_recebidos.front().faixas.empty()) {
        navegador.mostra_catalogo(std::move(catalogos_recebidos.front()));
        if (baixar_catalogo_ao_chegar) {
          const std::string nome_da_lista = navegador.nome_do_catalogo();
          std::size_t quantidade_de_faixas_encomendadas = 0;
          for (const nucleo::FaixaDoCatalogo& faixa :
               navegador.faixas_do_catalogo()) {
            estaleiro.encommenda(encommenda_do_catalogo(faixa, nome_da_lista));
            ++quantidade_de_faixas_encomendadas;
          }
          recado_da_lista = std::to_string(quantidade_de_faixas_encomendadas) + " faixas encomendadas";
        }
      }
      baixar_catalogo_ao_chegar = false;
      aviso_da_rede = recado_da_lista;
    }
    if (novidades.playlist) {
      auto& pedidos_da_playlist = novidades.playlist->carga;
      auto& recado_da_playlist = novidades.playlist->recado;
      if (std::exchange(baixa_playlist_ao_chegar, false)) {
        for (nucleo::Pedido& pedido : pedidos_da_playlist)
          estaleiro.encommenda(std::move(pedido));
        if (!pedidos_da_playlist.empty())
          recado_da_playlist = std::to_string(pedidos_da_playlist.size()) +
                              " faixas encomendadas";
      }
      aviso_da_rede = recado_da_playlist;
    }
    // Prompts e menus mantêm a seleção estável até a aplicação do novo índice.
    std::vector<nucleo::RegistroDaBaixa> indexadas;
    std::string erro_da_indexacao;
    const bool confirma = tui::assenta_novidade(digita) && !menu.aberto && painel_de_recursos.tipo == tui::TipoDeRecurso::Fechado &&
        correio_da_indexacao.colhe(&indexadas, &erro_da_indexacao);
    if (novidades.acervo_novo || (confirma && erro_da_indexacao.empty())) {
      livraria.reabre();
      navegador.recarrega();
    }
    if (confirma) {
      for (const auto& registro : indexadas) {
        nucleo::Faixa faixa;
        std::error_code erro;
        const auto caminho = std::filesystem::weakly_canonical(registro.caminho, erro);
        const bool disponivel = erro_da_indexacao.empty() && !erro &&
            std::filesystem::is_regular_file(caminho, erro) && !erro &&
            std::filesystem::file_size(caminho, erro) > 0 && !erro &&
            livraria.acha_por_caminho(caminho.string(), faixa);
        estaleiro.confirma_biblioteca(registro.id, disponivel, erro_da_indexacao);
      }
    }
    if (novidades.contagem && !novidades.contagem->carga.empty())
      total_do_acervo = novidades.contagem->carga.front();
    if (novidades.varredura)
      aviso_da_rede = std::move(novidades.varredura->recado);
    // Uma troca de música acompanha a linha pelo caminho, inclusive em shuffle.
    // Prompts e menus mantêm o alvo estável até serem fechados.
    if (tui::assenta_novidade(digita) && !menu.aberto && painel_de_recursos.tipo == tui::TipoDeRecurso::Fechado && !ajuda.aberta) {
      const auto agora = tocador.retracto();
      navegador.acompanha_faixa(agora.faixa ? *agora.faixa : std::string{});
    }
  };

  // As escolhas são retractos da interface. O painel não recebe punho de
  // banco nem de motor; esta ponte traduz identidades em acções da applicação.
  const auto entradas_do_recurso = [&](tui::TipoDeRecurso tipo) {
    std::vector<tui::EntradaDeRecurso> entradas;
    if (tipo == tui::TipoDeRecurso::Visualizacoes) {
      for (const auto& visual : tui::visualizacoes())
        entradas.push_back({std::string(visual.chave), std::string(visual.nome),
                            visual.modo == modo_visual ? "modo atual" : "Enter para usar"});
    } else if (tipo == tui::TipoDeRecurso::Equalizador) {
      const auto ganhos = tocador.equalizacao();
      for (const auto& curva : nucleo::curvas_do_equalizador())
        entradas.push_back({"curva:" + std::string(curva.chave), std::string(curva.nome),
                            curva.ganhos == ganhos ? "curva atual" : "Enter aplica a curva"});
      for (std::size_t indice_da_banda = 0; indice_da_banda < ganhos.size(); ++indice_da_banda)
        entradas.push_back({"banda:" + std::to_string(indice_da_banda),
            std::to_string(nucleo::FREQUENCIAS_DO_EQUALIZADOR[indice_da_banda]) + " Hz",
            std::to_string(ganhos[indice_da_banda]) + " dB · ←/→ ajustam"});
    } else if (tipo == tui::TipoDeRecurso::Favoritas) {
      for (const auto& faixa : gostos.favoritas()) {
        std::error_code erro;
        const bool disponivel = std::filesystem::is_regular_file(faixa.caminho, erro) && !erro;
        entradas.push_back({faixa.caminho, faixa.titulo,
            faixa.artista + " · " + faixa.album + (disponivel ? "" : " · arquivo ausente"), disponivel});
      }
    } else if (tipo == tui::TipoDeRecurso::Comandos) {
      const tui::ContextoDaPaleta contexto{!navegador.caminho_eleito().empty(),
          navegador.secao() == tui::Secao::NoRol || navegador.secao() == tui::Secao::Rois,
          tui::aba_da_secao(navegador.secao()) == tui::Aba::Download,
          !navegador.faixas_do_catalogo().empty()};
      const auto& comandos = tui::catalogo_de_comandos();
      for (std::size_t indice_do_comando = 0; indice_do_comando < comandos.size(); ++indice_do_comando) {
        const auto& comando = comandos[indice_do_comando];
        if (comando.tecla)
          entradas.push_back({std::to_string(indice_do_comando), comando.descricao,
              comando.grupo + " · " + comando.atalho, tui::comando_disponivel(comando, contexto)});
      }
    }
    return entradas;
  };
  const auto abre_recurso = [&](tui::TipoDeRecurso tipo) {
    const std::string titulo = tipo == tui::TipoDeRecurso::Visualizacoes ? "VISUALIZAÇÕES"
        : tipo == tui::TipoDeRecurso::Equalizador ? "EQUALIZADOR · só o áudio do MySong"
        : tipo == tui::TipoDeRecurso::Favoritas ? "FAVORITAS" : "PALETA DE COMANDOS";
    const std::string instrucao = tipo == tui::TipoDeRecurso::Equalizador ? "Curva: Enter · banda: ←/→ · 0: plano · Tab: digitar/ajustar"
        : tipo == tui::TipoDeRecurso::Favoritas ? "Enter: tocar lista filtrada · u: tocar a seguir · Delete: desmarcar"
        : "Enter aplica a escolha";
    tui::abre_recursos(painel_de_recursos, tipo, titulo, entradas_do_recurso(tipo), instrucao);
  };

  std::unordered_set<std::string> caminhos_das_favoritas;
  std::uint64_t revisao_das_favoritas = std::numeric_limits<std::uint64_t>::max();
  auto pintor = ftxui::Renderer([&] {
    // O banco muda muito menos que o espectro. Reconstituir a relação a cada
    // pulso visual faria sessenta consultas por segundo para os mesmos raios.
    const auto revisao_dos_gostos = gostos.revisao();
    if (revisao_das_favoritas != revisao_dos_gostos) {
      caminhos_das_favoritas.clear();
      for (const auto& favorita : gostos.favoritas()) caminhos_das_favoritas.insert(favorita.caminho);
      revisao_das_favoritas = revisao_dos_gostos;
    }
    lousa.recupera();
    const auto cena = sessao_terminal.retrato();
    const auto dimensoes = ftxui::Terminal::Size();
    if (!cena.visivel) {
      apresentacao_das_imagens.invalida();
      for (const auto& alteracao : miniaturas_da_pauta.atualiza({}))
        lousa.tira(alteracao.miniatura.identidade);
      lousa.tira_tudo(); lousa.drena();
      chapa_posta = false;
      repete_lousa.store(lousa.pendente());
      return ftxui::emptyElement();
    }
    const auto imagens = redimensionamento.observa(dimensoes.dimx,dimensoes.dimy);
    const auto agora_das_imagens = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    const auto passo_do_carregamento = static_cast<std::size_t>(agora_das_imagens / 80);
    if (imagens.ocultar) {
      apresentacao_das_imagens.invalida();
      galeria.descarta_pedidos();
      miniaturas_da_pauta.atualiza({});
      lousa.tira_tudo(); lousa.drena(); chapa_posta = false;
    }
    tui::Retracto retracto = retracto_do(tocador, projector);
    retracto.acervo = total_do_acervo;
    if (painel_de_recursos.tipo != tui::TipoDeRecurso::Fechado) {
      apresentacao_das_imagens.invalida();
      for (const auto& alteracao : miniaturas_da_pauta.atualiza({}))
        lousa.tira(alteracao.miniatura.identidade);
      lousa.tira("capa"); lousa.tira(tui::IDENTIDADE_DA_LETRA);
      chapa_posta = false; lousa.drena(); repete_lousa.store(lousa.pendente());
      return tui::elemento_dos_recursos(painel_de_recursos, dimensoes.dimx, dimensoes.dimy);
    }
    if (painel_das_prioridades.aberto) {
      apresentacao_das_imagens.invalida();
      for (const auto& alteracao : miniaturas_da_pauta.atualiza({}))
        lousa.tira(alteracao.miniatura.identidade);
      lousa.tira("capa"); lousa.tira(tui::IDENTIDADE_DA_LETRA);
      chapa_posta = false; lousa.drena(); repete_lousa.store(lousa.pendente());
      tui::atualiza_prioridades(painel_das_prioridades, tocador.prioridades());
      return tui::painel_de_prioridades(painel_das_prioridades, dimensoes.dimx, dimensoes.dimy);
    }
    if (painel_das_partes.aberto) {
      apresentacao_das_imagens.invalida();
      for (const auto& alteracao : miniaturas_da_pauta.atualiza({}))
        lousa.tira(alteracao.miniatura.identidade);
      lousa.tira("capa"); lousa.tira(tui::IDENTIDADE_DA_LETRA);
      chapa_posta = false; lousa.drena(); repete_lousa.store(lousa.pendente());
      const auto medida = ftxui::Terminal::Size();
      return tui::painel_de_separacao(painel_das_partes, separador.retrato(), tocador.retracto(), medida.dimx, medida.dimy);
    }
    if (painel_das_escutas.aberto) {
      apresentacao_das_imagens.invalida();
      // Imagens externas não podem ficar sobre a tela de estatísticas.
      for (const auto& alteracao : miniaturas_da_pauta.atualiza({}))
        lousa.tira(alteracao.miniatura.identidade);
      lousa.tira("capa");
      lousa.tira(tui::IDENTIDADE_DA_LETRA);
      chapa_posta = false;
      lousa.drena();
      repete_lousa.store(lousa.pendente());
      const auto agora = std::chrono::steady_clock::now();
      if (painel_das_escutas.atualizar || agora - painel_das_escutas.ultima_consulta >= std::chrono::seconds(1)) {
        const auto atual = tocador.retracto();
        painel_das_escutas.resumo = escutas.resumo(painel_das_escutas.dias,
            atual.faixa ? *atual.faixa : std::string{});
        painel_das_escutas.ultima_consulta = agora;
        painel_das_escutas.atualizar = false;
      }
      const auto medida = ftxui::Terminal::Size();
      return tui::painel_de_escutas(painel_das_escutas.resumo, painel_das_escutas.dias,
          static_cast<std::size_t>(std::max(0, medida.dimx)),
          static_cast<std::size_t>(std::max(0, medida.dimy)));
    }
    if (tui::usa_mp3(std::max(0,dimensoes.dimx),std::max(0,dimensoes.dimy)) &&
        digita == Digita::Nada && !ajuda.aberta && !menu.aberto) {
      apresentacao_das_imagens.invalida();
      for (const auto& alteracao : miniaturas_da_pauta.atualiza({}))
        lousa.tira(alteracao.miniatura.identidade);
      lousa.tira_tudo(); lousa.drena(); chapa_posta = false;
      repete_lousa.store(lousa.pendente());
      caixas = {};
      if (foco != tui::Focavel::Tocar && foco != tui::Focavel::Anterior && foco != tui::Focavel::Seguinte)
        foco = tui::Focavel::Tocar;
      return tui::elemento_do_mp3(retracto,std::max(0,dimensoes.dimx),std::max(0,dimensoes.dimy),&caixas.cabecalho);
    }
    // A tela INTEIRA, sem desconto algum. A conta velha tirava-lhe quatro
    // collunhas de orla e cinco linhas de guarnição (a marca, o topo, o
    // transporte, o rodapé e as duas da orla); a sala da issue #102 não tem
    // orla, e as linhas que ella gasta reparte-as ella propria.
    const ftxui::Dimensions medida_da_tela = ftxui::Terminal::Size();
    const std::filesystem::path capa_do_painel =
        retracto.titulo.empty() ? std::filesystem::path() : arquivario.de(retracto.titulo).caminho;
    const nucleo::Medida medida_da_capa =
        capa_do_painel.empty() ? nucleo::Medida{}
                               : arquivario.de(retracto.titulo).medida;
    const tui::GeometriaDoQuadro geometria = tui::geometria_do_quadro(
        {medida_da_tela.dimx > 0
             ? static_cast<std::size_t>(medida_da_tela.dimx)
             : 0,
         medida_da_tela.dimy > 0
             ? static_cast<std::size_t>(medida_da_tela.dimy)
             : 0,
         digita != Digita::Nada, vigilia.tem_foco(),
         foco == tui::Focavel::Capa, lousa.disponivel(), capa_do_painel,
         medida_da_capa},
        geometria_anterior ? &*geometria_anterior : nullptr);
    geometria_anterior = geometria;
    reconciliador_da_capa.deseja(geometria);
    tui::Sala sala = geometria.sala;
    const bool na_baixa = tui::aba_da_secao(navegador.secao()) == tui::Aba::Download;
    const std::size_t altura_das_baixas = na_baixa ? tui::altura_das_baixas(sala.pauta.altura) : 0;
    sala.pauta.y += altura_das_baixas;
    sala.pauta.altura -= altura_das_baixas;
    caixas_das_baixas = {};
    const std::size_t altura_por_faixa =
        tui::secao_de_faixas(navegador.secao()) ? tui::ALTURA_DA_FAIXA : 1;
    primeira_linha = tui::primeira_a_mostrar(
        navegador.eleito(), navegador.vista().size(),
        sala.pauta.altura / altura_por_faixa, primeira_linha);
    caixas.primeira_linha = primeira_linha;  // a rolagem d'este quadro
    // O menu começa depois da miniatura. Seu rectangulo serve tanto ao
    // pintor como á lousa: só a imagem realmente coberta troca para texto.
    ftxui::Box linha_alvo_do_menu = tui::caixa_por_pintar();
    tui::Rectangulo area_do_menu;
    if (menu.aberto) {
      if (menu.faixa >= primeira_linha && menu.faixa - primeira_linha < sala.pauta.altura / altura_por_faixa)
        linha_alvo_do_menu = {
          static_cast<int>(sala.pauta.x + (altura_por_faixa > 1 ? tui::LARGURA_DA_MINIATURA + 1 : 0)),
          static_cast<int>(sala.pauta.x + sala.pauta.largura) - 1,
          static_cast<int>(sala.pauta.y + (menu.faixa - primeira_linha) * altura_por_faixa),
          static_cast<int>(sala.pauta.y + (menu.faixa - primeira_linha + 1) * altura_por_faixa - 1)};
      const auto medida_do_menu = tui::medida_do_menu(menu);
      const auto canto_do_menu = tui::ancora_do_menu(linha_alvo_do_menu, medida_do_menu, geometria.largura, geometria.altura);
      area_do_menu = {static_cast<std::size_t>(canto_do_menu.x), static_cast<std::size_t>(canto_do_menu.y), medida_do_menu.largura, medida_do_menu.altura};
    }
    auto miniaturas = tui::miniaturas_da_lista(
        navegador.vista(), primeira_linha, sala.pauta,
        !imagens.suspensas && lousa.disponivel() && tui::secao_de_faixas(navegador.secao()),
        [&](const std::string& faixa) { return arquivario.de(faixa).caminho; });
    miniaturas.erase(std::remove_if(miniaturas.begin(), miniaturas.end(), [&](const auto& miniatura) {
      return tui::rectangulos_se_cruzam(miniatura.caixa, area_do_menu);
    }), miniaturas.end());
    // A capa em cellas fica POR BAIXO da nativa, nunca um buraco de espaços.
    // Preparamos o lote inteiro antes de o publicar: uma miniatura lenta não
    // pode ser dada por pronta só porque o cano aceitou os bytes da ordem.
    const bool oculta_miniaturas = ajuda.aberta || (arrasto.pegou && arrasto.andou);
    if (oculta_miniaturas) miniaturas.clear();
    bool miniaturas_prontas = true;
    for (const auto& miniatura : miniaturas) {
      const auto& faixa_da_miniatura = navegador.vista()[miniatura.indice].chave;
      galeria.capa(faixa_da_miniatura, tui::LARGURA_DA_MINIATURA, tui::ALTURA_DA_FAIXA);
      miniaturas_prontas &= galeria.pronta(faixa_da_miniatura, tui::LARGURA_DA_MINIATURA, tui::ALTURA_DA_FAIXA);
    }

    // A letra e a ficha relêem-se sómente quando a faixa muda.
    if (retracto.titulo != letra_de_qual) {
      letra_de_qual = retracto.titulo;
      letra = retracto.titulo.empty()
                  ? std::vector<nucleo::LinhaDaLetra>()
                  : nucleo::le_lrc_do_disco(retracto.titulo);
      estado.letra_plana = letra.empty() && !retracto.titulo.empty()
          ? nucleo::le_letra_plana_do_disco(retracto.titulo) : std::vector<std::string>{};
      estado.primeira_linha_da_letra = 0;
      nucleo::Faixa d_ella;
      livraria.acha_por_caminho(retracto.titulo, d_ella);
      ficha = tui::ficha_da_faixa(retracto.titulo, d_ella.titulo, d_ella.artista,
                                  d_ella.album);
      // Os PICOS morrem com a faixa (issue #132): o pico da que sahiu accendia
      // a primeira batida da que entra, e na côr da familia errada.
      dinamica_do_espectro.zera();
      // A CHAPA DO PRIMEIRO VERSO (issue #161) rasteriza-se assim que a faixa
      // muda, e não quando elle chega: o pango-view corre duas vezes na
      // primeira chamada, e esperá-lo com a musica já a andar é o que fazia a
      // primeira fala chegar tarde. As seguintes já se adiantavam.
      if (!imagens.suspensas && !letra.empty() && !sala.letra.vazio())
        letreiro.chapa(tui::pedido_da_chapa_da_letra(
            tui::verso_do_bloco(letra, -1, sala.letra.largura),
            static_cast<std::size_t>(ftxui::string_width(
                tui::verso_do_bloco(letra, -1, sala.letra.largura)))));
      // A ONDA da faixa (issue #131) colhe-se n'um fio de fundo: o ffmpeg leva
      // um segundo na primeira vez, e o quadro não espera por elle. Até chegar,
      // o meio da fita mostra a barra chata.
      onda_da_faixa.clear();
      if (!retracto.titulo.empty()) {
        const std::string caminho = retracto.titulo;
        ao_fundo.emplace_back([caminho, &correio_da_onda] {
          std::vector<nucleo::Onda> colhida;
          colhida.push_back(nucleo::colhe_onda(caminho));
          correio_da_onda.poe(std::move(colhida), caminho);
        });
      }
    }
    // A onda que chegou (issue #131) assenta só se for da faixa que AINDA toca:
    // a que sahiu entretanto morre no correio.
    {
      std::vector<nucleo::Onda> chegadas;
      std::string de_qual;
      if (correio_da_onda.colhe(&chegadas, &de_qual) &&
          de_qual == retracto.titulo && !chegadas.empty())
        onda_da_faixa = std::move(chegadas.front().pontos);
    }
    // O CONTEXTO que o rotulo pede: a fonte na busca da rede, o nome da lista na
    // pergunta do apagar. Os demais modos ignoram-no.
    const std::string contexto_do_campo =
        digita == Digita::EscolhePlaylist
            ? (nucleo::url_da_faixa_na_playlist(url_a_decidir).empty()
                ? "1 lista inteira | Esc cancela"
                : "1 lista inteira | 2 só esta música | Esc cancela")
        : digita == Digita::ConfirmaFaixa ? titulo_em_causa
        : digita == Digita::Confirma
            ? navegador.nome_do_rol_eleito()
            : std::string(nucleo::nome_da_fonte(fonte_da_busca));
    // A CHAPA por cima da pauta. A somma é das linhas Á VISTA, e não do
    // acervo: com filtro posto, o operador ha de ler a conta do que VÊ.
    tui::Chapa chapa;
    chapa.onde = tui::onde_da_chapa(navegador.secao(), navegador.trilha(),
                                    navegador.nome_do_catalogo());
    if (navegador.secao() == tui::Secao::Rois && !navegador.nome_do_rol_eleito().empty())
      chapa.onde += " ▸ " + navegador.nome_do_rol_eleito();
    chapa.quantas = navegador.vista().size();
    chapa.especie = tui::especie_da_secao(navegador.secao());
    chapa.contador_de_sons = tui::secao_de_faixas(navegador.secao());
    for (const tui::Linha& qual : navegador.vista())
      chapa.duracao += qual.duracao;
    chapa.vista = tui::nome_da_vista(navegador.secao());
    // A pauta vazia não pinta recado algum (issue #111): o conselho sobe á
    // chapa, que é a linha em que se lê o estado do logar em que se está.
    if (navegador.vista().empty())
      chapa.conselho = tui::conselho_do_vazio(navegador.secao(),
                                              !navegador.termo().empty());
    // As ENCOMMENDAS ganham logar proprio na DOWNLOAD, que é onde a issue as
    // pede por cima da lista. Nas outras abas ellas descem ao recado, que alli
    // a linha não é d'ellas e o que importa é a secção em que se está.
    const nucleo::Andamento retrato_das_baixas = estaleiro.andamento();
    pagina_das_baixas = acompanhamento_das_baixas.atualiza(
        retrato_das_baixas, pagina_das_baixas);
    const std::string andamento =
        nucleo::texto_do_andamento(retrato_das_baixas);
    if (na_baixa) chapa.encommendas = altura_das_baixas
        ? std::to_string(retrato_das_baixas.em_curso) + " baixando · " +
          std::to_string(retrato_das_baixas.na_espera) + " na fila"
        : nucleo::texto_das_baixas(retrato_das_baixas, pagina_das_baixas);
    if (na_baixa && !chapa.encommendas.empty()) chapa.conselho.clear();
    // O RECADO da chapa: o que a trilha carregava á direita. Junta-se por
    // ordem de urgencia, e cada pedaço sahe INTEIRO ou não sahe: o que não
    // couber no que a chapa deixa fica de fóra, em vez de se cortar a meio da
    // palavra. Mediu-se nos dumps, antes d'esta conta: «a rede está vazia:
    // busca prime», e n'outro o «(s)» perdido, que é a tecla a apertar.
    const std::size_t sobra = tui::espaco_do_recado(chapa, sala.chapa.largura);
    std::string dito;
    const auto junta = [&dito, sobra](const std::string& pedaco) {
      if (pedaco.empty()) return;
      const std::size_t pede =
          static_cast<std::size_t>(ftxui::string_width(dito)) +
          (dito.empty() ? 0u : 2u) +
          static_cast<std::size_t>(ftxui::string_width(pedaco));
      if (pede > sobra) return;
      if (!dito.empty()) dito += "  ";
      dito += pedaco;
    };
    // A ordem é a da URGENCIA, e é ella que decide quem fica de fóra. O que
    // está a CORRER vem antes do que já aconteceu: a varredura e as baixas
    // antes do aviso, que o aviso é desfecho e elles são obra em curso.
    if (!trabalhador_da_varredura.concluiu()) junta("a varrer o acervo...");
    if (!na_baixa) junta(andamento);
    // A FONTE diz-se na secção da rede, e sempre: a lista pode ser da fonte
    // anterior por um instante, que a busca é assynchrona.
    if (navegador.secao() == tui::Secao::Rede)
      junta(std::string(nucleo::nome_da_fonte(fonte_da_busca)));
    junta(aviso_da_rede);
    // A lista ALVO diz-se havendo alguma, e em toda secção: é para onde o `a`
    // manda a faixa, e o operador não ha de o adivinhar.
    if (navegador.rol_corrente() != 0 &&
        navegador.secao() != tui::Secao::NoRol)
      junta("\ue0b1 " + navegador.nome_corrente());
    if (!navegador.termo().empty()) junta("[" + navegador.termo() + "]");
    // A janella do video cala-se por si quando ella morre: é a pergunta ao
    // processo que o diz, e não bandeira nossa que pudesse ficar a mentir.
    if (projector.rodando())
      junta("video: " + projector.faixa().filename().string());
    chapa.recado = dito;
    // A capa em cellas é preparada tambem com a lousa de pé. Serve de base
    // visivel na entrega: o backend pode chegar depois, mas nunca encontra
    // um rectangulo vazio onde antes estava o loading.
    const bool pela_lousa =
        geometria.sobreposicao == tui::EstadoDaSobreposicao::Visivel &&
        !tui::rectangulos_se_cruzam(geometria.rectangulo_da_capa, area_do_menu);
    static const nucleo::CapaPintada kSemArte;
    if (!imagens.suspensas)
      galeria.capa(retracto.titulo, sala.capa.largura, sala.capa.altura);
    const auto* capa_preparada = imagens.suspensas ? nullptr
        : galeria.consulta(retracto.titulo, sala.capa.largura, sala.capa.altura);
    const auto& arte = capa_preparada == nullptr ? kSemArte : *capa_preparada;
    // O rectangulo da lousa nasce DENTRO do da sala, e guarda a proporção da
    // imagem: é o mesmo tecto de quarenta e cinco por cento que o chafa recebe.
    const tui::Rectangulo& rectangulo = geometria.rectangulo_da_capa;
    // A ARTE mede-se pelo que se vae pintar, e não pelo tecto: a capa de 16 por
    // 9 sahe mais baixa, e o que ella deixa fica para o espectro.
    const bool preparando_capa = !imagens.suspensas && capa_preparada == nullptr;
    const auto medida_preparada = nucleo::rectangulo_da_capa(medida_da_capa,
        sala.capa.largura, sala.capa.altura, nucleo::CELLULA_DA_CASA);
    const std::size_t alt_arte = pela_lousa ? rectangulo.altura
        : (imagens.suspensas || preparando_capa)
            ? (medida_preparada.linhas > 0 ? medida_preparada.linhas : sala.capa.altura)
            : tui::linhas_da_arte(arte, sala.capa.altura);
    // A ORLA do foco come duas linhas (issue #107), e a conta do espectro
    // desconta-as: sem o desconto, o pé do painel sahia aparado em silencio
    // emquanto a capa tivesse o foco.
    const bool capa_com_foco = foco == tui::Focavel::Capa;
    const tui::Rectangulo abaixo =
        tui::espectro_abaixo_da(sala, alt_arte + (capa_com_foco ? 2 : 0));
    // Os centros em hertz (issue #104), colhidos UMA vez: a escala é do
    // contracto do analisador, e o punho d'elle não abre as bordas que o
    // nucleo assentou.
    static const std::vector<float> centros_em_hertz =
        tui::centros_da_escala(nucleo::QUANTAS_BANDAS);
    // O TEMPO REAL do quadro (issue #132), e não os cincoenta milesimos do
    // compasso: quadro que se atrasa derrubaria o pico de menos, e a meia-vida
    // é conta de segundos. Calado, os picos zerão-se, que batida não ha no que
    // se não ouve.
    const std::vector<float> bandas = tocador.bandas();
    const std::vector<float> picos_do_quadro = dinamica_do_espectro.retrato();
    const tui::Quadro quadro = tui::compor_visualizacao(modo_visual, bandas, abaixo.largura,
                                           abaixo.altura, retracto.mudo,
                                           centros_em_hertz, picos_do_quadro);
    // Tela estreita não pinta painel algum, e com elle vão-se a capa, o
    // espectro e a letra: roubar da pauta, que é onde se navega, para mostrar
    // arte seria trocar o que serve pelo que enfeita.
    //
    // A CAIXA da arte (issue #95) pendura-se aqui, no punho que a sala recebe:
    // assim a lavra irmã da lousa troca o INTERIOR do rectangulo sem tocar na
    // caixa. Esvazia-se a cada quadro, que painel que se não pinta não ha de
    // deixar caixa velha a apanhar cliques.
    // A ORDEM á lousa nasce da mesma geometria que compõe este quadro. O
    // `reflect` continua servindo ao rato; coordenada de imagem já não depende
    // da caixa preenchida pelo quadro anterior.
    const bool mostrar_capa_nativa = nucleo::ordem_da_capa(
        pela_lousa && !imagens.suspensas, vigilia.tem_foco(), !capa_do_painel.empty(),
        !ajuda.aberta) == nucleo::OrdemDaCapa::Poe;
    std::string assinatura_das_imagens = std::to_string(lousa.geracao_do_processo()) + ":" + std::to_string(cena.geracao);
    for (const auto& miniatura : miniaturas)
      assinatura_das_imagens += nucleo::ordem_de_por(miniatura.identidade, miniatura.imagem,
          static_cast<int>(miniatura.caixa.x), static_cast<int>(miniatura.caixa.y), miniatura.caixa.largura, miniatura.caixa.altura);
    if (mostrar_capa_nativa)
      assinatura_das_imagens += nucleo::ordem_de_por("capa", capa_do_painel,
          static_cast<int>(rectangulo.x), static_cast<int>(rectangulo.y), rectangulo.largura, rectangulo.altura);
    const auto geracao_da_apresentacao = apresentacao_das_imagens.deseja(
        geometria.largura, geometria.altura, std::move(assinatura_das_imagens));
    apresentacao_das_imagens.confirma_preparo(geracao_da_apresentacao,
        !imagens.suspensas && miniaturas_prontas && (!mostrar_capa_nativa || capa_preparada != nullptr));
    caixas.capa = tui::caixa_por_pintar();
    // O RIO (issue #109). A letra não toma mais o logar do espectro: nasce na
    // base d'elle e sobe por cima. Escondido o rio pelo `l`, o quadro d'elle sae
    // VAZIO, e a composição devolve o espectro tal qual; faixa sem `.lrc` faz o
    // mesmo por si, que letra alguma se inventa.
    //
    // Resolve-se ANTES das chapas (issue #110) por ser d'elle que sae a caixa da
    // chapa da linha corrente, que vae pela mesma lousa d'ellas.
    // O VERSO CORRENTE (issue #157): elle é funcção da posição, e de mais nada.
    // O rio que subia morreu; o bloco fica QUIETO debaixo da capa.
    const int verso_corrente =
        mostra_letra.load() ? nucleo::linha_corrente(letra, retracto.posicao)
                            : -1;
    // As chapas XIROD das abas foram retiradas: os rótulos comuns da barra
    // usam o negrito do terminal, e nenhuma imagem deve ficar pendurada.
    const std::size_t escritas = lousa.escritas();
    std::filesystem::path ultima_chapa;
    lousa.tira("aba_mysong");
    lousa.tira("aba_playlists");
    lousa.tira("aba_download");
    // A CHAPA DA LINHA CORRENTE (issue #110), ao lado das das abas e pela mesma
    // lousa: o verso que se canta cristaliza em XIROD sobre as cellas d'elle. O
    // mono continua pintado por baixo, e por isso sem lousa nada falta.
    // A caixa do bloco vem do quadro ANTERIOR (issue #161): é a unica que diz
    // onde elle está DE FACTO, que a sala conta a capa pelo tecto e a de 16 por
    // 9 sahe mais baixa. Medida pela sala, a imagem cahia abaixo do bloco, e o
    // verso apparecia duas vezes.
    const tui::ChapaDaLetra da_letra = tui::ordem_da_chapa_parada(
        letra, verso_corrente, caixas.letra,
        !imagens.suspensas && lousa.disponivel() && letreiro.disponivel(), vigilia.tem_foco(),
        mostra_letra.load());
    // A CHAPA DE PÉ (issue #165) é a MESMA condição que manda pô-la, e não uma
    // segunda conta: assim a cella nunca fica em branco sem que a imagem venha.
    bool chapa_de_pe = false;
    const std::filesystem::path* cristal = nullptr;
    if (da_letra.poe)
      cristal = &letreiro.chapa(
          tui::pedido_da_chapa_da_letra(da_letra.verso, da_letra.cellulas));
    if (cristal == nullptr || cristal->empty()) {
      lousa.tira(tui::IDENTIDADE_DA_LETRA);
      chapa_posta = false;
    } else {
      // LIMPAR ANTES DE PÔR (issue #163): a janella do Überzug++ conserva o que
      // a imagem anterior pintou FÓRA da nova, e o verso que sae é quasi sempre
      // mais largo que o que entra: ficavam as duas pontas d'elle na tela, uma
      // de cada lado. Tira-se sómente quando a chapa é OUTRA, que tirar a mesma
      // a cada quadro faria a lettra piscar.
      const tui::AssignaturaDaChapa agora = tui::assignatura_da(da_letra);
      if (tui::limpa_antes_de_por(assignatura_posta, agora, chapa_posta))
        lousa.tira(tui::IDENTIDADE_DA_LETRA);
      assignatura_posta = agora;
      chapa_posta = true;
      chapa_de_pe = true;
      // TRES fileiras (issue #157), que é o corpo GRANDE que elle pediu: a
      // chapa cobre as cellas que a sala reservou ao verso.
      lousa.poe(tui::IDENTIDADE_DA_LETRA, *cristal, da_letra.collunha,
                da_letra.linha, da_letra.cellulas, tui::FILEIRAS_DO_VERSO);
      // E a chapa do VERSO não fica de empurrão, o que é MEDIÇÃO d'esta prova,
      // e não escrupulo: o empurrão encolhe a imagem a UMA cella, e a do verso
      // é dez vezes mais larga que alta; a altura arredonda a ZERO, e o
      // Überzug++ aborta na redimensão (a asserção `inv_scale_x > 0` do OpenCV)
      // levando comsigo a capa e as tres abas. A das abas é quasi quadrada, e
      // é ella que o `ultima_chapa` guarda.
    }
    // A PROXIMA rasteriza-se ao NASCER d'ella, e não no instante em que se
    // canta: o pango-view corre duas vezes na primeira chamada, e esperá-lo com
    // a voz já a cantar deixaria em mono o quadro em que a linha cristaliza.
    // O VERSO SEGUINTE rasteriza-se adeantado, para que a troca não apanhe o
    // pango-view a frio: elle corre duas vezes na primeira chamada.
    if (!imagens.suspensas && verso_corrente >= 0 &&
        static_cast<std::size_t>(verso_corrente) + 1 < letra.size() &&
        !sala.letra.vazio()) {
      const std::string proximo = tui::verso_do_bloco(
          letra, verso_corrente + 1, sala.letra.largura);
      if (!proximo.empty())
        letreiro.chapa(tui::pedido_da_chapa_da_letra(
            proximo, static_cast<std::size_t>(ftxui::string_width(proximo))));
    }
    // O EMPURRÃO, e sómente havendo ordem nova: a chapa do VERSO tem uma
    // linha, e a janella de uma linha do Überzug++ fica preta até que outra
    // ordem chegue. As das abas passaram a duas (issue #126) e desenham-se
    // sósinhas; é a d'ellas que empurra, que a do verso aborta na reducção.
    if (!ultima_chapa.empty() && lousa.escritas() != escritas)
      lousa.empurra(ultima_chapa);
    // Não ha «loading -> vazio -> imagem». Quando o preparo acaba, a capa
    // calculada entra no proprio quadro. Ella permanece ali se a lousa ainda
    // estiver decodificando ou se o tmux esconder sua janella por um instante.
    ftxui::Element quadro_da_arte = (imagens.suspensas || preparando_capa)
        ? tui::elemento_do_carregamento(sala.capa.largura, alt_arte, passo_do_carregamento)
        : tui::elemento_da_arte(arte, sala.capa.largura, alt_arte);
    // A CAIXA fica por DENTRO da orla do foco (issue #107), e é de proposito:
    // é ella que a lousa lê para saber onde pôr a janella da imagem, e medida
    // por fóra a imagem sahiria por cima do quadro que a assignala.
    ftxui::Element quadro_com_caixa =
        std::move(quadro_da_arte) | ftxui::reflect(caixas.capa);
    if (capa_com_foco)
      quadro_com_caixa = tui::orla_do_foco(std::move(quadro_com_caixa));
    // O RIO já se resolveu lá em cima, antes das chapas (issue #110): é d'elle
    // que sae a caixa da chapa da linha corrente, e a chapa vae pela mesma
    // lousa das abas. Aqui só se compõe o que d'elle sahiu.
    // A FICHA do que sôa (issue #134) na primeira fileira do painel, por cima
    // da arte: o nome deixou a fita, que a ordem d'elle não lhe deixou logar.
    ftxui::Element painel =
        sala.painel.vazio()
            ? ftxui::emptyElement()
            : ftxui::vbox(
                  {tui::elemento_da_ficha(ficha, sala.ficha.largura),
                   tui::elemento_do_painel(
                       std::move(quadro_com_caixa),
                       ftxui::vbox({(mostra_letra.load() && !estado.letra_plana.empty()
                                  ? tui::elemento_da_letra_plana(estado.letra_plana,
                                      estado.primeira_linha_da_letra, sala.letra.largura, sala.letra.altura)
                                  : tui::elemento_da_letra_parada(
                                        mostra_letra.load()
                                            ? letra
                                            : std::vector<nucleo::LinhaDaLetra>(),
                                        verso_corrente, sala.letra.largura,
                                        sala.letra.altura, chapa_de_pe)) |
                                        ftxui::reflect(caixas.letra),
                                    tui::progresso_sobre_o_espectro(
                                      tui::elemento_do_espectro(quadro), onda_da_faixa,
                                      retracto.posicao, retracto.duracao, abaixo.largura,
                                      foco == tui::Focavel::Trilho, &caixas.cabecalho.trilho)}),
                       sala.painel.largura)});
    // AS DUAS METADES. O `size` na altura mede EXACTAMENTE o que a sala contou,
    // pela razão que a composição velha ensinou: por menos, o pé da tela fica
    // em branco; por mais, o rodapé sahe d'ella.
    ftxui::Element coluna_da_lista = ftxui::emptyElement();
    if (!sala.pauta.vazio() || !sala.chapa.vazio()) {
      coluna_da_lista = ftxui::vbox(
          {tui::elemento_da_chapa(chapa, sala.chapa.largura),
           tui::painel_das_baixas(retrato_das_baixas, pagina_das_baixas,
                                  altura_das_baixas, caixas_das_baixas),
           // A caixa da PAUTA INTEIRA pendura-se aqui (issue #107), e não dentro
           // da tabella: é a caixa que o FOCO lê para saltar ás visinhas.
           //
           // O cinge da ALTURA vem antes d'ella, e é o que a faz existir sempre:
           // a pauta vazia da issue #111 devolve `emptyElement`, que não pede
           // linha alguma, e caixa de altura zero não é candidata a salto. Sem o
           // cinge, o foco não tornava á pauta d'uma lista de listas vazia.
           tui::elemento_da_tabella(navegador, primeira_linha, sala.pauta.altura,
                                    sala.pauta.largura, retracto.titulo,
                                    &caixas.linhas, &arrasto, true, imagens.suspensas ? nullptr : &galeria, nullptr, &caminhos_das_favoritas, &caixas.raios, imagens.suspensas, passo_do_carregamento) |
               ftxui::size(ftxui::HEIGHT, ftxui::EQUAL,
                           static_cast<int>(sala.pauta.altura)) |
               ftxui::reflect(caixas.pauta)});
    }
    // A FITA leva a onda da faixa ao meio (issue #134), e com ella a caixa do
    // trilho: o clique que busca é agora um clique na fita.
    ftxui::Element fita = tui::elemento_do_cabecalho(
        retracto, tui::aba_da_secao(navegador.secao()), onda_da_faixa,
        sala.cabecalho.largura, &caixas.cabecalho, foco, sala.cabecalho.altura,
        vigilia.animacao_travada(), true, sala.painel.vazio());
    // A ORDEM da tela nova (issue #125): o corpo abre na PRIMEIRA linha, e o pé
    // toma o campo e a fita. O trilho
    // morreu na issue #134: a onda no meio da fita é o progresso.
    const int altura_do_meio = std::max(
        static_cast<int>(sala.painel.altura),
        static_cast<int>(sala.pauta.altura + altura_das_baixas + (sala.chapa.vazio() ? 0 : 1)));
    std::vector<ftxui::Element> tudo = {
        tui::elemento_das_colunas(sala, std::move(coluna_da_lista),
            std::move(painel), static_cast<std::size_t>(altura_do_meio))};
    if (!sala.campo.vazio())
      tudo.push_back(tui::elemento_do_campo(digita, contexto_do_campo,
                                            termo_em_curso,
                                            sala.campo.largura));
    tudo.push_back(std::move(fita));
    ftxui::Element corpo = ftxui::vbox(std::move(tudo));
    if (menu.aberto) {
      corpo = ftxui::dbox(
          {std::move(corpo),
           tui::flutuante_do_menu(
               menu, linha_alvo_do_menu, sala.cabecalho.largura,
               medida_da_tela.dimy > 0
                   ? static_cast<std::size_t>(medida_da_tela.dimy)
                   : 0)});
    }
    // O HELP (issue #133) flutua por cima de TUDO, menu incluido: é a peça
    // mais de cima da tela, e é a ultima a compor-se por isso mesmo.
    // A drenagem corre ao cabo do quadro. Se o cano recusou bytes, pede-se
    // outro passo somente emquanto houver linha pendente; quadro parado e
    // lousa quieta continuam sem despertar algum.
    // Post feito DURANTE o desenho executa-se na volta seguinte do FTXUI,
    // depois do TerminalFlush d'este quadro. A confirmação é do desenho da
    // capa em cellas; não fingimos que o Überzug++ confirmou seus pixels.
    if (apresentacao_das_imagens.precisa_apresentar(geracao_da_apresentacao)) {
      tela.Post([&, geracao_da_apresentacao, largura = geometria.largura,
                 altura = geometria.altura, miniaturas, mostrar_capa_nativa,
                 capa_do_painel, rectangulo, geracao_da_geometria = geometria.geracao, cena] {
        apresentacao_das_imagens.confirma_desenho(geracao_da_apresentacao);
        const auto tamanho_atual = ftxui::Terminal::Size();
        const bool visivel = sessao_terminal.retrato().visivel;
        if (!apresentacao_das_imagens.pode_publicar(geracao_da_apresentacao,
            static_cast<std::size_t>(std::max(0, tamanho_atual.dimx)),
            static_cast<std::size_t>(std::max(0, tamanho_atual.dimy)), redimensionamento.movendo(), visivel)) return;
        if (largura == 0 || altura == 0) return;
        for (const auto& alteracao : miniaturas_da_pauta.atualiza(miniaturas)) {
          const auto& miniatura = alteracao.miniatura;
          if (alteracao.remover) lousa.tira(miniatura.identidade);
          else lousa.poe(miniatura.identidade, miniatura.imagem,
              static_cast<int>(miniatura.caixa.x), static_cast<int>(miniatura.caixa.y), miniatura.caixa.largura, miniatura.caixa.altura);
        }
        if (mostrar_capa_nativa)
          lousa.poe("capa", capa_do_painel, static_cast<int>(rectangulo.x), static_cast<int>(rectangulo.y), rectangulo.largura, rectangulo.altura);
        else lousa.tira("capa");
        // O tmux só recebe reexibição quando sua cena mudou de facto. O antigo
        // despertar a cada 500 ms disputava a apresentação com o próprio tmux.
        if (cena.geracao != cena_reexibida && lousa.tem_imagens()) {
          lousa.reexibe();
          cena_reexibida = cena.geracao;
        }
        const bool entregues = lousa.drena() && !lousa.pendente();
        apresentacao_das_imagens.confirma_envio(geracao_da_apresentacao, entregues);
        if (entregues) reconciliador_da_capa.confirma(geracao_da_geometria);
        repete_lousa.store(lousa.pendente());
      });
    }
    repete_lousa.store(lousa.pendente());
    if (!ajuda.aberta) return corpo;
    return ftxui::dbox(
        {std::move(corpo),
         tui::flutuante_da_ajuda(
             ajuda, sala.cabecalho.largura,
             medida_da_tela.dimy > 0
                 ? static_cast<std::size_t>(medida_da_tela.dimy)
                 : 0,
             &caixa_da_ajuda)});
  });

  // vai_para_aba, o caminho das teclas `1` `2` `3`, n'um logar só. Sahe do
  // ramo d'ellas porque o clique na aba (issue #95) percorre o MESMO caminho:
  // duas copias d'estes recados divergiriam na primeira issue que mexesse
  // n'uma d'ellas, e o dedo veria um aviso e a tecla outro.
  //
  // A aba DOWNLOAD abre mesmo sem achados: o progresso da baixa por URL
  // vive ali antes de qualquer busca.
  const auto vai_para_aba = [&](tui::Aba qual) {
    if (navegador.vai_para(tui::secao_da_aba(qual))) {
      if (qual == tui::Aba::Download) {
        const auto quantas = estaleiro.andamento().registros.size();
        pagina_das_baixas = quantas ? quantas - 1 : 0;
      }
      return;
    }
    aviso_da_rede = "a rede está vazia: busca primeiro (s)";
  };

  // Depois da escolha, a lista é lida no fio de fundo e só então encommendada.
  const auto inicia_playlist = [&](const std::string& url) {
    navegador.vai_para(tui::Secao::Rede);
    const nucleo::Fonte fonte =
        !nucleo::id_da_playlist(url).empty() ? nucleo::Fonte::Spotify
        : url.find("music.youtube.com") != std::string::npos
            ? nucleo::Fonte::YouTubeMusic : nucleo::Fonte::YouTube;
    if (fonte == nucleo::Fonte::Spotify) {
      baixar_catalogo_ao_chegar = true;
      trabalhador_do_catalogo.pede(url);
      aviso_da_rede = "a ler a playlist do Spotify...";
    } else {
      baixa_playlist_ao_chegar = true;
      trabalhador_da_playlist.pede(url, fonte);
      aviso_da_rede = "a ler a playlist...";
    }
  };

  // abre_o_menu_na, o menu sobre a faixa de indice `qual`, que se ELEGE
  // primeiro. Eleger ao abrir é o que o gerenciador de arquivos d'elle faz com
  // o botão direito, e é o que deixa o menu chamar as ordens que já existem:
  // ellas trabalham todas sobre a ELEITA, e menu que abrisse n'outra faixa
  // pediria um segundo caminho para cada uma d'ellas.
  // elege_a_linha, leva a eleição ao indice pedido pelo sobe e pelo desce, que
  // SATURAM. É o mesmo caminho que o clique já anda, e não punho novo.
  const auto elege_a_linha = [&](std::size_t qual) {
    while (navegador.eleito() != qual) {
      const std::size_t antes = navegador.eleito();
      antes < qual ? navegador.desce() : navegador.sobe();
      if (navegador.eleito() == antes) break;  // saturou: acabou a lista
    }
  };

  // arruma_a_faixa, cumpre o que o arrasto pediu (issue #153). No ACERVO pela
  // ordem propria da bibliotheca (issue #152); dentro de uma LISTA pelos passos
  // que o `K` e o `J` já dão, um de cada vez, que é o punho que o roleiro tem.
  // Fóra d'essas duas vistas nada se move, e o arrasto nem chega aqui.
  const auto arruma_a_faixa = [&](std::size_t de, std::size_t para) {
    if (de == para) return;
    const std::vector<tui::Linha>& vista = navegador.vista();
    if (de >= vista.size() || para >= vista.size()) return;
    if (navegador.secao() == tui::Secao::Busca) {
      const std::string qual = vista[de].chave;
      if (!livraria.move_faixa(qual, para)) {
        aviso_da_rede = "não se pôde arrumar essa faixa";
        return;
      }
      navegador.recarrega();
      elege_a_linha(para);
      return;
    }
    if (navegador.secao() != tui::Secao::NoRol && navegador.secao() != tui::Secao::Rois) return;
    if (navegador.secao() == tui::Secao::Rois &&
        (vista[de].lista_mae == 0 || vista[de].lista_mae != vista[para].lista_mae)) return;
    // A ordem gravada sobrevive ao filtro. A distancia entre as linhas da
    // tela não contaria as musicas escondidas pelo termo de busca.
    const int distancia_na_lista = vista[para].numero - vista[de].numero;
    const std::size_t passos = static_cast<std::size_t>(std::abs(distancia_na_lista));
    elege_a_linha(de);
    for (std::size_t passo = 0; passo < passos; ++passo)
      if (!(de < para ? navegador.desce_no_rol() : navegador.sobe_no_rol())) {
        aviso_da_rede = "não se pôde arrumar essa faixa";
        return;
      }
  };

  const auto alterna_favorita_eleita = [&] {
    const auto caminho = navegador.caminho_eleito();
    if (caminho.empty()) { aviso_da_rede = "Escolha uma faixa local para marcar como favorita."; return; }
    nucleo::Faixa faixa;
    livraria.acha_por_caminho(caminho, faixa);
    faixa.caminho = caminho;
    if (faixa.titulo.empty()) faixa.titulo = std::filesystem::path(caminho).filename().string();
    const auto marcada = gostos.alterna_favorita(faixa);
    aviso_da_rede = !marcada ? gostos.erro() : *marcada ? "Música marcada como favorita." : "Favorita desmarcada.";
    if (marcada && navegador.secao() == tui::Secao::Favoritas) navegador.recarrega();
  };

  const auto abre_o_menu_na = [&](std::size_t qual) {
    while (navegador.eleito() != qual) {
      const std::size_t antes = navegador.eleito();
      antes < qual ? navegador.desce() : navegador.sobe();
      if (navegador.eleito() == antes) break;  // saturou: acabou a lista
    }
    const std::string caminho = navegador.caminho_eleito();
    if (caminho.empty()) {
      aviso_da_rede = "o menu é da faixa: elege uma primeiro";
      return;
    }
    nucleo::Faixa d_ella;
    livraria.acha_por_caminho(caminho, d_ella);
    tui::abre_o_menu(menu, navegador.eleito(),
                     tui::ficha_da_faixa(caminho, d_ella.titulo, d_ella.artista,
                                         d_ella.album)
                         .titulo,
                     navegador.rois());
  };

  // cria_a_lista_com, a lista NOVA já com a faixa eleita dentro, que é o que o
  // item NOVA LISTA COM ESTA promette (issue #96). Vae pelo roleiro, e não pelo
  // `cria_rol` do navegador: esse não devolve o id da que nasceu, e sem o id
  // não ha onde juntar. Passa-se ás listas a seguir, como o `c` já passava:
  // quem cria uma lista quer vê-la, e vê-la é o modo de conferir que nasceu.
  const auto cria_a_lista_com = [&](const std::string& nome) {
    const std::string caminho = navegador.caminho_eleito();
    const int qual = roleiro.cria(nome);
    if (qual == 0) {
      aviso_da_rede = "esse nome já existe, ou é vazio";
      return;
    }
    roleiro.junta(qual, caminho);
    navegador.mostra_rois();
    aviso_da_rede = "«" + nome + "» criada com a faixa";
  };

  // junta_na_lista, a faixa eleita na lista de id `qual`, que é a que o submenu
  // escolheu. Chama o roleiro, e não o `junta_ao_rol` do navegador: esse junta
  // na lista CORRENTE, e a corrente não é a que se escolheu; mudar a corrente
  // por um item de menu faria o `a` seguinte juntar n'outra lista sem que
  // ninguem lh'o tivesse pedido.
  const auto junta_na_lista = [&](int qual) {
    const std::string caminho = navegador.caminho_eleito();
    if (qual == 0 || caminho.empty() || !roleiro.junta(qual, caminho)) {
      aviso_da_rede = "não se pôde juntar á lista";
      return;
    }
    navegador.recarrega();  // dentro d'ella, a faixa apparece no mesmo quadro
    for (const nucleo::Rol& rol : menu.listas)
      if (rol.id == qual) aviso_da_rede = "juntada a «" + rol.nome + "»";
  };

  tui::CliqueNaLinha clique_na_linha;
  const auto trata_evento = [&](const ftxui::Event& tecla) {
    // O FOCO DO PAINEL trata-se ANTES até do modo de digitar (issue #82):
    // escape de foco não é tecla, e não ha de virar «não» de confirmação nem
    // letra no termo em curso.
    switch (tui::gesto_do_foco(tecla)) {
      case tui::GestoDoFoco::Ganha:
        vigilia.ganha();
        alterna_rastreamento_do_rato(true);
        return true;
      case tui::GestoDoFoco::Perde:
        vigilia.perde();
        alterna_rastreamento_do_rato(false);
        // A imagem continua visível quando perde o foco, para manter na tela 
        // caso o operador mude para outro pane.
        return true;
      case tui::GestoDoFoco::Alheio: break;
    }
    // Tecla de gente só chega a painel focado: adormecida, a vigilia acorda
    // aqui e a tecla SEGUE ao seu fluxo de sempre. Desperta ou sem noticia,
    // nada ha que acordar, e noticia de foco tecla nenhuma dá.
    if (!vigilia.pede_batida() && tui::eh_tecla_de_gente(tecla))
      vigilia.ganha();
    // O AVISO vale por UM gesto. Elle diz o DESFECHO do que se acabou de
    // fazer, e a tecla seguinte apaga-o ANTES de correr, para que o ramo que
    // ella tomar escreva o seu. Sem este prazo o aviso ficava pregado na chapa
    // a sessão inteira, e comia o logar que a conta do recado reservaria ao
    // andamento das baixas, que é obra em curso e não desfecho velho.
    if (tui::eh_tecla_de_gente(tecla)) aviso_da_rede.clear();
    // O MENU DE CONTEXTO (issue #96) toma TODA tecla emquanto está aberto, e
    // por isso trata-se ANTES do rato e do modo de digitar. É o mesmo logar em
    // que o campo já consome, e pela mesma razão: sem elle, a seta andava na
    // pauta por baixo do menu, e o alvo mudava sem que ninguem o visse.
    if (painel_de_recursos.tipo != tui::TipoDeRecurso::Fechado) {
      const auto pedido = tui::tecla_nos_recursos(painel_de_recursos, tecla);
      const auto* entrada = tui::recurso_eleito(painel_de_recursos);
      // Copia ANTES de reconstruir as linhas do painel depois d'uma alteração.
      const auto eleita = entrada ? *entrada : tui::EntradaDeRecurso{};
      if (pedido == tui::PedidoDeRecurso::Fechar) painel_de_recursos.tipo = tui::TipoDeRecurso::Fechado;
      else if (painel_de_recursos.tipo == tui::TipoDeRecurso::Visualizacoes &&
               pedido == tui::PedidoDeRecurso::Ativar && entrada) {
        const auto modo = tui::modo_visual_de(eleita.identidade);
        if (modo) {
          modo_visual = *modo;
          const bool salvo = gostos.guarda_preferencia("visualizacao", eleita.identidade);
          painel_de_recursos.aviso = salvo ? "Modo aplicado e guardado." : "Modo aplicado nesta sessão; falhou a gravação.";
          tui::substitui_entradas(painel_de_recursos, entradas_do_recurso(painel_de_recursos.tipo));
        }
      } else if (painel_de_recursos.tipo == tui::TipoDeRecurso::Equalizador &&
                 (pedido == tui::PedidoDeRecurso::Ativar || pedido == tui::PedidoDeRecurso::Aumentar ||
                  pedido == tui::PedidoDeRecurso::Diminuir || pedido == tui::PedidoDeRecurso::Zerar)) {
        auto ganhos = tocador.equalizacao();
        bool altera = pedido == tui::PedidoDeRecurso::Zerar;
        if (altera) ganhos.fill(0);
        else if (entrada && eleita.identidade.rfind("curva:", 0) == 0 && pedido == tui::PedidoDeRecurso::Ativar) {
          for (const auto& curva : nucleo::curvas_do_equalizador())
            if (eleita.identidade == "curva:" + std::string(curva.chave)) { ganhos = curva.ganhos; altera = true; }
        } else if (entrada && eleita.identidade.rfind("banda:", 0) == 0 &&
                   (pedido == tui::PedidoDeRecurso::Aumentar || pedido == tui::PedidoDeRecurso::Diminuir)) {
          const auto indice_da_banda = static_cast<std::size_t>(std::stoul(eleita.identidade.substr(6)));
          if (indice_da_banda < ganhos.size()) {
            ganhos[indice_da_banda] = std::clamp(ganhos[indice_da_banda] +
                (pedido == tui::PedidoDeRecurso::Aumentar ? 1 : -1), -12, 12);
            altera = true;
          }
        }
        if (altera) {
          if (!acoes.equalizar(ganhos)) painel_de_recursos.aviso = "A libmpv recusou o filtro; a curva anterior foi conservada.";
          else painel_de_recursos.aviso = gostos.guarda_preferencia("equalizador", nucleo::guarda_ganhos(ganhos))
              ? "Curva aplicada e guardada." : "Curva aplicada nesta sessão; falhou a gravação.";
          tui::substitui_entradas(painel_de_recursos, entradas_do_recurso(painel_de_recursos.tipo));
        }
      } else if (painel_de_recursos.tipo == tui::TipoDeRecurso::Favoritas && entrada) {
        if (pedido == tui::PedidoDeRecurso::Retirar) {
          nucleo::Faixa faixa; faixa.caminho = eleita.identidade;
          painel_de_recursos.aviso = gostos.marca_favorita(faixa, false) ? "Favorita desmarcada." : gostos.erro();
          tui::substitui_entradas(painel_de_recursos, entradas_do_recurso(painel_de_recursos.tipo));
        } else if (pedido == tui::PedidoDeRecurso::Enfileirar && eleita.habilitada)
          painel_de_recursos.aviso = acoes.tocar_a_seguir(eleita.identidade) ? "Em tocar a seguir." : "Já aguarda em tocar a seguir.";
        else if (pedido == tui::PedidoDeRecurso::Ativar && eleita.habilitada) {
          std::vector<std::string> faixas;
          std::size_t indice_da_faixa = 0;
          for (const auto indice_visivel : painel_de_recursos.visiveis) {
            const auto& favorita = painel_de_recursos.entradas[indice_visivel];
            if (!favorita.habilitada) continue;
            if (favorita.identidade == eleita.identidade) indice_da_faixa = faixas.size();
            faixas.push_back(favorita.identidade);
          }
          if (acoes.tocar_lista(faixas, indice_da_faixa)) painel_de_recursos.tipo = tui::TipoDeRecurso::Fechado;
          else painel_de_recursos.aviso = "Não foi possível tocar a favorita; confira o arquivo.";
        }
      } else if (painel_de_recursos.tipo == tui::TipoDeRecurso::Comandos &&
                 pedido == tui::PedidoDeRecurso::Ativar && entrada) {
        const auto indice_do_comando = static_cast<std::size_t>(std::stoul(eleita.identidade));
        const auto& comandos = tui::catalogo_de_comandos();
        if (indice_do_comando < comandos.size()) comando_da_paleta = comandos[indice_do_comando].tecla;
        painel_de_recursos.tipo = tui::TipoDeRecurso::Fechado;
      }
      return true;
    }
    if (painel_das_prioridades.aberto) {
      const auto pedido = tui::tecla_nas_prioridades(painel_das_prioridades, tecla);
      if (pedido == tui::PedidoDasPrioridades::Fechar) painel_das_prioridades.aberto = false;
      else if (pedido == tui::PedidoDasPrioridades::Retirar || pedido == tui::PedidoDasPrioridades::Limpar) {
        const auto revisao = painel_das_prioridades.retracto.revisao;
        const bool feito = pedido == tui::PedidoDasPrioridades::Retirar
            ? acoes.retirar_da_prioridade(painel_das_prioridades.indice_do_pedido, revisao)
            : acoes.limpar_prioridades(revisao);
        painel_das_prioridades.aviso = feito ? "Pedidos atualizados."
            : "A fila mudou durante a escolha. Confira e tente novamente.";
      } else {
        const auto ordem = tui::ordem_da_tecla(tecla, retracto_do(tocador, projector));
        if (ordem.verbo == tui::Verbo::Pausar || ordem.verbo == tui::Verbo::Retomar ||
            ordem.verbo == tui::Verbo::Proxima || ordem.verbo == tui::Verbo::Anterior ||
            ordem.verbo == tui::Verbo::Volume || ordem.verbo == tui::Verbo::Mudo)
          cumprir(ordem, acoes, sahir, vigilia);
      }
      return true;
    }
    if (painel_das_partes.aberto) {
      if (tecla == ftxui::Event::Character('?')) {
        painel_das_partes.aberto = false;
        tui::alterna_a_ajuda(ajuda);
        return true;
      }
      return painel_das_partes.tecla(tecla, separador, tocador);
    }
    if (painel_das_escutas.aberto) {
      if (tecla == ftxui::Event::Escape || tecla == ftxui::Event::Character('e') ||
          tecla == ftxui::Event::Character('q')) painel_das_escutas.aberto = false;
      else if (tecla == ftxui::Event::Character('1') || tecla == ftxui::Event::Character('2') ||
               tecla == ftxui::Event::Character('3')) {
        painel_das_escutas.dias = tecla == ftxui::Event::Character('1') ? 7 :
            tecla == ftxui::Event::Character('2') ? 30 : 0;
        painel_das_escutas.atualizar = true;
      } else if (tecla == ftxui::Event::Character('?')) {
        painel_das_escutas.aberto = false;
        tui::alterna_a_ajuda(ajuda);
      } else {
        const auto ordem = tui::ordem_da_tecla(tecla, retracto_do(tocador, projector));
        if (ordem.verbo == tui::Verbo::Pausar || ordem.verbo == tui::Verbo::Retomar ||
            ordem.verbo == tui::Verbo::Proxima || ordem.verbo == tui::Verbo::Anterior ||
            ordem.verbo == tui::Verbo::Volume || ordem.verbo == tui::Verbo::Mudo)
          cumprir(ordem, acoes, sahir, vigilia);
      }
      return true;
    }
    // O HELP (issue #133) toma TODA tecla e todo clique emquanto está aberto,
    // e trata-se ANTES do menu e do campo: é a peça mais de cima da tela, e o
    // que está por baixo d'ella não ha de mudar debaixo de quem lê.
    if (ajuda.aberta) {
      const ftxui::Dimensions tela = ftxui::Terminal::Size();
      const std::size_t maxima = tui::rolagem_maxima(tui::medida_da_ajuda(
          tela.dimx > 0 ? static_cast<std::size_t>(tela.dimx) : 0,
          tela.dimy > 0 ? static_cast<std::size_t>(tela.dimy) : 0));
      if (tecla.is_mouse()) {
        ftxui::Event copia = tecla;  // o punho do rato é não const no FTXUI
        tui::rato_na_ajuda(ajuda, caixa_da_ajuda, copia.mouse(), maxima);
        return true;
      }
      tui::tecla_na_ajuda(ajuda, tecla, maxima);
      return true;
    }
    tui::Ordem ordem_do_menu;
    if (menu.aberto) {
      const tui::RespostaDoMenu escolha = tui::tecla_no_menu(menu, tecla);
      switch (escolha.pedido) {
        case tui::PedidoDoMenu::Nada: return true;  // consumida, e nada mais
        // Os TRES que a tecla já cumpre desaguam na taboada de sempre, e não
        // ganham caminho proprio: TOCAR é o Entra da eleita, e os outros dous
        // são o F2 e o Delete. Dous caminhos para renomear divergiriam na
        // primeira issue que mexesse n'um d'elles.
        case tui::PedidoDoMenu::Toca: ordem_do_menu = {tui::Verbo::Entra}; break;
        case tui::PedidoDoMenu::Renomeia:
          ordem_do_menu = {tui::Verbo::RenomeiaFaixa};
          break;
        case tui::PedidoDoMenu::Apaga:
          ordem_do_menu = {tui::Verbo::ApagaFaixa};
          break;
        case tui::PedidoDoMenu::Junta:
          junta_na_lista(escolha.lista);
          return true;
        case tui::PedidoDoMenu::NovaLista:
          digita = Digita::NomeComEsta;
          termo_em_curso.clear();
          return true;
      }
    }
    if (digita == Digita::Nada && mostra_letra.load() &&
        !estado.letra_plana.empty() && tecla.is_mouse()) {
      auto evento = tecla;
      const auto& mouse = evento.mouse();
      if (caixas.letra.Contain(mouse.x, mouse.y)) {
        if (mouse.button == ftxui::Mouse::WheelDown) {
          estado.primeira_linha_da_letra = std::min(
              estado.primeira_linha_da_letra + 1, estado.letra_plana.size() - 1);
          return true;
        }
        if (mouse.button == ftxui::Mouse::WheelUp) {
          if (estado.primeira_linha_da_letra > 0) --estado.primeira_linha_da_letra;
          return true;
        }
      }
    }
    // O RATO (issue #95) trata-se AQUI, antes do modo de digitar: dentro do modo
    // toda tecla se engole, e o clique nunca chegaria a fechar o campo.
    tui::Ordem ordem_do_rato;
    // O ALVO vem do RATO quando o evento é do rato, e do FOCO quando é o Enter
    // ou o Espaço n'uma peça que não é a pauta (issue #107). A taboada do gesto
    // é a MESMA, e é isso que faz a tecla apertar o botão exactamente como o
    // dedo o aperta: caminho proprio daria duas verdades sobre o que cada peça
    // faz, e ellas desencontrar-se-hiam na primeira issue que mexesse n'uma.
    //
    // A guarda do `digita` é o que deixa o campo e a pergunta ficarem com o
    // Enter d'elles: com modo modal aberto, este ramo não corre.
    if (tecla.is_mouse() && digita == Digita::Nada &&
        tui::aba_da_secao(navegador.secao()) == tui::Aba::Download) {
      auto copia = tecla;
      const auto& rato = copia.mouse();
      if (rato.button == ftxui::Mouse::Left && rato.motion == ftxui::Mouse::Pressed) {
        if (caixas_das_baixas.acao.Contain(rato.x, rato.y)) {
          if (caixas_das_baixas.recomecar) estaleiro.recomeca(caixas_das_baixas.id);
          else estaleiro.para(caixas_das_baixas.id);
          return true;
        }
        if (caixas_das_baixas.seguinte.Contain(rato.x, rato.y)) {
          ++pagina_das_baixas;
          return true;
        }
        if (caixas_das_baixas.anterior.Contain(rato.x, rato.y)) {
          const auto total = estaleiro.andamento().registros.size();
          if (total) pagina_das_baixas = (pagina_das_baixas % total + total - 1) % total;
          return true;
        }
      }
    }
    const bool pelo_foco = !tecla.is_mouse() && digita == Digita::Nada &&
                           foco != tui::Focavel::Pauta &&
                           (tecla == ftxui::Event::Return ||
                            tecla == ftxui::Event::Character(' '));
    // O ARRASTO (issue #153) trata-se ANTES da taboada do clique: elle governa
    // o botão a descer, a mão a andar e o botão a subir, e sómente deixa seguir
    // o caminho de sempre quando não ha movimento a cumprir. A vista diz se se
    // deixa arrumar: o acervo e o dentro de uma lista sim; os artistas, os
    // albuns e os achados da rede não, que alli a ordem não é do operador.
    bool clique_confirmado = false;
    if (tecla.is_mouse() && digita == Digita::Nada) {
      ftxui::Event d_agora = tecla;
      const ftxui::Mouse mao = d_agora.mouse();
      if (mao.button == ftxui::Mouse::Left && mao.motion == ftxui::Mouse::Pressed) {
        for (std::size_t indice_do_raio = 0; indice_do_raio < caixas.raios.size(); ++indice_do_raio)
          if (caixas.raios[indice_do_raio].Contain(mao.x, mao.y)) {
            elege_a_linha(caixas.primeira_linha + indice_do_raio);
            alterna_favorita_eleita();
            clique_na_linha = {};
            return true;
          }
        const auto alvo_da_lista = tui::alvo_do_ponto(caixas, mao.x, mao.y);
        if (alvo_da_lista.peca == tui::Peca::Linha && navegador.secao() == tui::Secao::Rois &&
            alvo_da_lista.indice < navegador.vista().size() && navegador.vista()[alvo_da_lista.indice].lista_mae == 0) {
          elege_a_linha(alvo_da_lista.indice);
          navegador.entra();
          clique_na_linha = {};
          return true;
        }
      }
      clique_confirmado = tui::confirma_clique(
          clique_na_linha, tui::alvo_do_ponto(caixas, mao.x, mao.y),
          mao.button, mao.motion);
      const bool pode_arrumar = navegador.secao() == tui::Secao::Busca ||
                                navegador.secao() == tui::Secao::NoRol ||
                                navegador.secao() == tui::Secao::Rois;
      const tui::RespostaDoArrasto d_elle = tui::gesto_do_arrasto(
          arrasto, tui::alvo_do_ponto(caixas, mao.x, mao.y), mao.button,
          mao.motion, pode_arrumar);
      switch (d_elle.gesto) {
        case tui::GestoDoArrasto::Arrasta: return true;  // sómente o pintor muda
        case tui::GestoDoArrasto::Larga:
          arruma_a_faixa(d_elle.de, d_elle.para);
          return true;
        // O PEGA e o DESISTE seguem á taboada do clique: pegar é eleger, e
        // desistir é o clique simples, que toca a faixa já eleita.
        case tui::GestoDoArrasto::Pega:
        case tui::GestoDoArrasto::Desiste:
        case tui::GestoDoArrasto::Nada: break;
      }
    }
    if (tecla.is_mouse() || pelo_foco) {
      ftxui::Event copia = tecla;  // o punho do rato é não const no FTXUI
      const ftxui::Mouse rato = pelo_foco ? ftxui::Mouse{} : copia.mouse();
      const tui::Retracto agora = retracto_do(tocador, projector);
      const tui::Alvo alvo_do_gesto =
          pelo_foco ? tui::alvo_do_foco(foco)
                    : tui::alvo_do_ponto(caixas, rato.x, rato.y);
      if (!pelo_foco && rato.button == ftxui::Mouse::Left &&
          alvo_do_gesto.peca == tui::Peca::Linha && !clique_confirmado)
        return true;
      const tui::GestoDoRato gesto = tui::gesto_do_alvo(
          alvo_do_gesto,
          pelo_foco ? ftxui::Mouse::Left : rato.button,
          pelo_foco || clique_confirmado ? ftxui::Mouse::Pressed : rato.motion,
          {digita != Digita::Nada, navegador.eleito(),
           navegador.vista().size(),
           // A duração vae ZERO com a janella do video de pé, e a guarda do
           // rato faz o resto: o clique na barra fica INERTE. A duração que
           // este retracto sabe é a do AUDIO pausado, e o video que corre é a
           // ELEITA, que nem sempre é a mesma faixa: video de cinco minutos com
           // audio de tres mandaria o video ao minuto tres por um clique no fim
           // da barra. A tecla já decidiu o mesmo por outro caminho, a busca
           // RELATIVA: d'ella não se sabe a posição sem lhe perguntar pelo
           // soquete, e a barra tambem não anda emquanto ella corre.
           agora.video ? 0.0 : agora.duracao});
      switch (gesto.gesto) {
        case tui::Gesto::Nada: return true;  // consumido: lixo que não vaza
        case tui::Gesto::FechaCampo:
          digita = Digita::Nada;
          termo_em_curso.clear();
          return true;
        case tui::Gesto::VaiParaAba: {
          // O indice vem da caixa que o dedo achou, e a ordem d'ellas é a da
          // fita. Aba fóra das tres não ha: a taboada do alvo só nomeia as
          // caixas que existem, e o `default` cahiria na primeira, calado.
          constexpr tui::Aba abas_do_menu[4] = {tui::Aba::MySong, tui::Aba::Favoritas, tui::Aba::Playlists,
                                         tui::Aba::Download};
          if (gesto.indice < 4) vai_para_aba(abas_do_menu[gesto.indice]);
          return true;
        }
        case tui::Gesto::Elege:
        case tui::Gesto::Toca:
          // Anda-se pelo sobe e pelo desce, que SATURAM: o navegador não ganha
          // `vai_a` por isto, e nem precisa, que o indice clicado está dentro
          // da fatia á vista. No Toca a volta é de zero passos.
          while (navegador.eleito() != gesto.indice) {
            const std::size_t antes = navegador.eleito();
            antes < gesto.indice ? navegador.desce() : navegador.sobe();
            if (navegador.eleito() == antes) break;  // saturou: acabou a lista
          }
          // O Toca SEGUE, e não pára aqui: elle é o Entra, e quem o cumpre é a
          // taboada de baixo. Parando, o segundo clique elegia o que já estava
          // eleito e mais nada, que foi o que a prova no pty accusou.
          if (gesto.gesto == tui::Gesto::Elege) return true;
          ordem_do_rato = {tui::Verbo::Entra};
          break;
        case tui::Gesto::RodaSobe:
        case tui::Gesto::RodaDesce:
          for (std::size_t passo = 0; passo < gesto.indice; ++passo)
            gesto.gesto == tui::Gesto::RodaSobe ? navegador.sobe()
                                                : navegador.desce();
          return true;
        // Os DOUS MODOS pelo segmento que os mostra. Alternar e cyclar são
        // punhos do tocador, e não «ler o retracto e depois escrever»: entre a
        // leitura e a escripta caberia o socket, e o clique assentaria o
        // contrario do que se viu.
        case tui::Gesto::AbreMenu: abre_o_menu_na(gesto.indice); return true;
        case tui::Gesto::Ajuda: tui::alterna_a_ajuda(ajuda); return true;
        case tui::Gesto::Embaralha: acoes.alterna_embaralhar(); return true;
        case tui::Gesto::Repete: acoes.cicla_repetir(); return true;
        case tui::Gesto::Anima: ordem_do_rato = {tui::Verbo::Anima}; break;
        // O MUDO pelo segmento do volume, e pela mesma razão dos dous modos:
        // quem guarda o numero e quem o devolve é o TOCADOR, de uma tomada só.
        case tui::Gesto::Muda: acoes.alterna_mudo(); return true;
        // Os que viram ORDEM. Não se cumprem aqui: desaguam na taboada de
        // sempre, que é quem sabe roteá-las ao video quando elle está de pé.
        case tui::Gesto::Anterior: ordem_do_rato = {tui::Verbo::Anterior}; break;
        case tui::Gesto::Proxima: ordem_do_rato = {tui::Verbo::Proxima}; break;
        case tui::Gesto::Busca:
          ordem_do_rato = {tui::Verbo::Buscar, gesto.alvo};
          break;
        case tui::Gesto::PausaOuRetoma:
          // O ⏯ e a capa perguntam á MESMA taboada do espaço: duas taboadas
          // dariam duas verdades sobre o que alternar quer dizer.
          ordem_do_rato =
              tui::ordem_da_tecla(ftxui::Event::Character(' '), agora);
          break;
      }
      // Parado não ha o que pausar, e ahi o gesto morre aqui, consumido.
      if (ordem_do_rato.verbo == tui::Verbo::Nada) return true;
    }
    if (digita == Digita::Nada && tecla == ftxui::Event::Character('B')) {
      if (ajustes.acervo.origem == nucleo::Origem::Argumento ||
          ajustes.acervo.origem == nucleo::Origem::Ambiente) {
        aviso_da_rede = "remova --acervo ou MYSONG_ACERVO para editar a biblioteca pela tela";
        return true;
      }
      digita = Digita::Biblioteca;
      termo_em_curso = ajustes.acervo.valor.string();
      return true;
    }
    // O MODO DE DIGITAR trata-se PRIMEIRO, e por inteiro: assim não ha caminho
    // por onde uma tecla chegue ás duas leituras.
    // A CONFIRMAÇÃO não é modo de digitar: é uma pergunta de uma tecla. Trata-se
    // antes do resto para que a letra «s» não vá parar ao termo em curso.
    if (digita == Digita::EscolhePlaylist) {
      if (tecla == ftxui::Event::Escape) {
        digita = Digita::Nada;
        url_a_decidir.clear();
        return true;
      }
      if (tecla == ftxui::Event::Character('1')) {
        inicia_playlist(url_a_decidir);
        digita = Digita::Nada;
        url_a_decidir.clear();
        return true;
      }
      if (tecla == ftxui::Event::Character('2')) {
        const std::string url = nucleo::url_da_faixa_na_playlist(url_a_decidir);
        if (url.empty()) return true;
        nucleo::Pedido pedido;
        pedido.url = url;
        pedido.fonte = url.find("music.youtube.com") != std::string::npos
            ? nucleo::Fonte::YouTubeMusic : nucleo::Fonte::YouTube;
        estaleiro.encommenda(std::move(pedido));
        navegador.vai_para(tui::Secao::Rede);
        digita = Digita::Nada;
        url_a_decidir.clear();
        aviso_da_rede = "uma música encommendada";
        return true;
      }
      return true;
    }
    if (digita == Digita::Confirma || digita == Digita::ConfirmaFaixa) {
      if (tecla == ftxui::Event::Character('s') ||
          tecla == ftxui::Event::Character('S')) {
        const bool era_faixa = digita == Digita::ConfirmaFaixa;
        digita = Digita::Nada;
        if (era_faixa) {
          aviso_da_rede =
              apaga_a_faixa(navegador.caminho_eleito(), livraria, roleiro);
          navegador.recarrega();  // a faixa sae da pauta no mesmo quadro
        } else if (!navegador.apaga_rol()) {
          aviso_da_rede = "não se pôde apagar";
        }
        return true;
      }
      if (tecla.is_character() || tecla == ftxui::Event::Escape ||
          tecla == ftxui::Event::Return) {
        digita = Digita::Nada;  // qualquer outra tecla é «não»
        return true;
      }
      return true;
    }
    if (digita != Digita::Nada) {
      if (tecla == ftxui::Event::Escape) {
        digita = Digita::Nada;
        termo_em_curso.clear();
        return true;
      }
      if (tecla == ftxui::Event::Return) {
        const Digita era = digita;
        digita = Digita::Nada;
        if (era == Digita::Biblioteca) {
          std::string razao;
          aviso_da_rede = nucleo::salva_acervo(ajustes.arquivo, termo_em_curso, &razao)
              ? "biblioteca salva; reinicie o MySong. Arquivos antigos permanecem na pasta anterior"
              : "não foi possível salvar: " + razao;
        } else if (era == Digita::Busca) {
          navegador.filtra(termo_em_curso);
        } else if (era == Digita::NomeNovo) {
          if (!navegador.cria_rol(termo_em_curso))
            aviso_da_rede = "esse nome já existe, ou é vazio";
        } else if (era == Digita::NomeComEsta) {
          cria_a_lista_com(termo_em_curso);
        } else if (era == Digita::TituloOutro) {
          const std::string qual = navegador.caminho_eleito();
          std::unique_lock<std::mutex> chave(tranca_do_acervo, std::try_to_lock);
          aviso_da_rede = chave.owns_lock()
              ? renomeia_a_faixa(qual, termo_em_curso, livraria, roleiro, tocador, gostos)
              : "aguarde a varredura terminar para renomear";
          navegador.recarrega();  // a pauta reflecte no mesmo quadro
        } else if (era == Digita::NomeOutro) {
          if (!navegador.renomeia_rol(termo_em_curso))
            aviso_da_rede = "esse nome já existe, ou é vazio";
        } else if (era == Digita::Lista) {
          if (!termo_em_curso.empty()) {
            baixar_catalogo_ao_chegar = false;
            trabalhador_do_catalogo.pede(termo_em_curso);
            aviso_da_rede = "a ler a lista do Spotify...";
          }
        } else if (era == Digita::Procura) {
          if (!termo_em_curso.empty()) {
            termo_da_rede = termo_em_curso;
            const nucleo::Fonte fonte = fonte_da_busca;
            if (fonte == nucleo::Fonte::Spotify) {
              trabalhador_da_busca.cancela();
              busca_no_catalogo(termo_em_curso);
            } else {
              trabalhador_da_busca.pede(termo_em_curso, fonte);
              aviso_da_rede = "a perguntar á rede...";
            }
          }
        } else if (!termo_em_curso.empty()) {
          const std::string url = termo_em_curso;
          if (nucleo::eh_playlist_url(url)) {
            url_a_decidir = url;
            digita = Digita::EscolhePlaylist;
            termo_em_curso.clear();
            return true;
          }
          navegador.vai_para(tui::Secao::Rede);
          // A baixa vae ao ESTALEIRO, e não a um fio erguido aqui. Elle tem o limite
          // declarado, conta o andamento, e a tela lê-o: duas encommendas seguidas
          // não se atropelam, e a segunda espera em vez de disputar a rede.
          nucleo::Pedido pedido;
          pedido.url = url;  // o resto vem da rede: o operador não disse
          if (url.find("open.spotify.com/") != std::string::npos)
            pedido.fonte = nucleo::Fonte::Spotify;
          else if (url.find("music.youtube.com/") != std::string::npos)
            pedido.fonte = nucleo::Fonte::YouTubeMusic;
          estaleiro.encommenda(pedido);
        }
        return true;
      }
      if (tecla == ftxui::Event::Backspace) {
        if (!termo_em_curso.empty()) termo_em_curso.pop_back();
        return true;
      }
      if (tecla.is_character()) {
        termo_em_curso += tecla.character();
        return true;
      }
      return true;  // dentro do modo, tecla alguma sahe para fóra
    }

    // AS SETAS (issue #107) andam pelo LAYOUT, e deixaram de voltar e de
    // entrar. Tratam DEPOIS do campo e da pergunta, e pela mesma razão que
    // ellas: com modo modal aberto, a tela não ha de mudar debaixo de quem
    // está a responder. Modo modal que venha depois d'este (o menu de contexto
    // da issue #96) trata-se ACIMA d'esta linha, e as setas cedem-lhe sem que
    // este ramo saiba d'elle.
    //
    // Dentro da PAUTA o `↑` e o `↓` continuam a andar na LISTA, e sómente no
    // alto d'ella o `↑` sobe ao cabeçalho: sahir da lista á primeira seta
    // tiraria ao operador o gesto que elle mais faz. O `←` e o `→` sahem para
    // as visinhas, e á esquerda da pauta não ha visinha alguma: a seta FICA, e
    // não volta degrau algum, que voltar é o Escape e o Backspace.
    if (const tui::Direcao rumo = tui::rumo_da_tecla(tecla);
        rumo != tui::Direcao::Nenhuma) {
      if (foco == tui::Focavel::Pauta) {
        if (rumo == tui::Direcao::Baixo) {
          navegador.desce();
          return true;
        }
        if (rumo == tui::Direcao::Cima && navegador.eleito() > 0) {
          navegador.sobe();
          return true;
        }
      }
      foco = tui::salto(caixas, foco, rumo);
      return true;
    }

    // AS TECLAS DAS ABAS (issue #102) tratam DEPOIS do campo e ANTES da
    // taboada geral. É a ordem que a barra tinha, e pela mesma razão: com o
    // campo aberto, o `1` é o algarismo um do termo, e não a aba.
    //
    // O ramo Alheio não retorna, e é elle que faz o atalho de sempre valer:
    // tecla que o cabeçalho não conhece segue ao commando e faz o que sempre
    // fez, sem que este arquivo repita a taboada de lá.
    switch (const tui::OrdemDaAba d_ella = tui::ordem_da_aba(tecla);
            d_ella.gesto) {
      case tui::GestoDaAba::Vai: vai_para_aba(d_ella.aba); return true;
      case tui::GestoDaAba::Cycla: {
        auto aba_destino = tui::aba_da_secao(navegador.secao());
        const std::size_t passos_entre_abas = tecla == ftxui::Event::TabReverse ? 3 : 1;
        for (std::size_t indice_do_passo = 0; indice_do_passo < passos_entre_abas; ++indice_do_passo)
          aba_destino = tui::aba_seguinte(aba_destino);
        vai_para_aba(aba_destino);
        return true;
      }
      case tui::GestoDaAba::CyclaVista: {
        // Fóra das MY SONG a tecla fica MUDA. A vista só se cycla alli, e a
        // chapa di-lo calando a palavra d'ella: sem esta guarda, um `o` por
        // engano dentro de uma lista ou nos achados da rede abandonava a
        // secção, e signal algum na tela dizia que a tecla fazia cousa alguma.
        if (tui::nome_da_vista(navegador.secao()).empty()) return true;
        const tui::Secao alvo = tui::vista_seguinte(
            navegador.secao(), !navegador.vista().empty());
        // Dos ARTISTAS DESCE-SE no eleito: os albuns que a bibliotheca sabe
        // listar são os D'ELLE, e `vai_para` recusaria o degrau sem trilha.
        if (alvo == tui::Secao::Albuns) navegador.entra();
        else navegador.vai_para(alvo);
        return true;
      }
      case tui::GestoDaAba::Alheio: break;
    }

    if (digita == Digita::Nada && (tecla == ftxui::Event::Character('[') ||
        tecla == ftxui::Event::Character(']') || tecla == ftxui::Event::Character('\\'))) {
      const auto atual = tocador.retracto();
      if (atual.faixa && nucleo::ajusta_atraso_da_letra(*atual.faixa,
          tecla == ftxui::Event::Character('[') ? -0.5 : 0.5, tecla == ftxui::Event::Character('\\'))) {
        letra = nucleo::le_lrc_do_disco(*atual.faixa);
        estado.letra_plana.clear(); chapa_posta = false;
        mostra_letra.store(true);
        aviso_da_rede = "Ajuste da letra salvo: " + std::to_string(nucleo::atraso_da_letra(*atual.faixa)) + "s";
      } else aviso_da_rede = "Esta faixa não tem letra com tempos para ajustar.";
      return true;
    }
    if (digita == Digita::Nada && tecla == ftxui::Event::Character('i')) {
      const auto atual = tocador.retracto();
      const auto tarefa = separador.retrato();
      painel_das_partes.aberto = true;
      painel_das_partes.aviso.clear();
      painel_das_partes.alvo = nucleo::separacao_ocupada(tarefa.estado) ? tarefa.original.string() :
          atual.faixa && !atual.faixa->empty() ? *atual.faixa : navegador.caminho_eleito();
      return true;
    }
    if (digita == Digita::Nada && tecla == ftxui::Event::Character('e')) {
      painel_das_escutas.aberto = true;
      painel_das_escutas.atualizar = true;
      return true;
    }
    // A TECLA `m` (issue #96): o menu sobre a ELEITA, que é o par de teclado do
    // botão direito. Trata-se AQUI, depois do campo e das abas, e não na
    // taboada do commando: ella não dá Ordem alguma, e verbo que sómente
    // abrisse caixa da tela seria verbo que o tocador nunca cumpriria.
    if (tui::aba_da_secao(navegador.secao()) == tui::Aba::Download &&
        (tecla == ftxui::Event::Character('P') || tecla == ftxui::Event::Character('R'))) {
      if (tecla == ftxui::Event::Character('P')) estaleiro.para(caixas_das_baixas.id);
      else estaleiro.recomeca(caixas_das_baixas.id);
      return true;
    }
    if (tecla == ftxui::Event::Character('C') &&
        tui::aba_da_secao(navegador.secao()) == tui::Aba::Download) {
      estaleiro.limpa_recentes();
      pagina_das_baixas = 0;
      return true;
    }
    if (tecla == ftxui::Event::Character('V') &&
        tui::aba_da_secao(navegador.secao()) == tui::Aba::Download) {
      ++pagina_das_baixas;
      return true;
    }
    if (tecla == ftxui::Event::Character('m')) {
      abre_o_menu_na(navegador.eleito());
      return true;
    }
    // A ordem vem do RATO quando o evento é do rato, e da tecla quando é da
    // tecla: a `ordem_da_tecla` não vê evento de rato algum, e o `switch`
    // abaixo cumpre-a sem saber por qual das duas portas ella entrou.
    const tui::Ordem ordem =
        ordem_do_menu.verbo != tui::Verbo::Nada ? ordem_do_menu
        : tecla.is_mouse() || pelo_foco
            ? ordem_do_rato
            : tui::ordem_da_tecla(tecla, retracto_do(tocador, projector), false);
    switch (ordem.verbo) {
      case tui::Verbo::Nada: return false;  // tecla alheia segue
      case tui::Verbo::Desce: navegador.desce(); return true;
      case tui::Verbo::Sobe: navegador.sobe(); return true;
      case tui::Verbo::AoPrincipio: navegador.ao_principio(); return true;
      case tui::Verbo::AoFim: navegador.ao_fim(); return true;
      case tui::Verbo::Volta:
        // No alto, a seta esquerda fica INERTE. Até a issue #102 ella abria a
        // barra, que era o unico logar mais á esquerda que havia; a aba está
        // agora ACIMA, e quem quer trocar de secção tem os algarismos e o Tab.
        navegador.volta();
        return true;
      case tui::Verbo::AbreBusca:
        digita = Digita::Busca;
        termo_em_curso.clear();
        return true;
      case tui::Verbo::AbreBaixa:
        digita = Digita::Url;
        termo_em_curso.clear();
        return true;
      case tui::Verbo::TrocaLetra:
        mostra_letra.store(!mostra_letra.load());
        return true;
      case tui::Verbo::Ajuda: tui::alterna_a_ajuda(ajuda); return true;
      case tui::Verbo::AbreVideo: {
        // O AUDIO CALA-SE PRIMEIRO, e sómente depois a janella abre. Nesta ordem,
        // e não na contraria: abrindo primeiro, ha um instante com os dous a tocar,
        // e é justamente o dobro que a tarefa proibe.
        const std::string qual = navegador.caminho_eleito();
        if (qual.empty()) {
          aviso_da_rede = "elege uma faixa primeiro";
          return true;
        }
        if (!nucleo::tem_video(qual)) {
          aviso_da_rede = std::string(nucleo::razao_da_fita(
              nucleo::Fita::SemVideo));
          return true;
        }
        tocador.pausar();
        const nucleo::Fita fita = projector.abre(qual);
        aviso_da_rede = fita == nucleo::Fita::Rodando
                            ? std::string()
                            : std::string(nucleo::razao_da_fita(fita));
        return true;
      }
      case tui::Verbo::AbreVisualizacoes: abre_recurso(tui::TipoDeRecurso::Visualizacoes); return true;
      case tui::Verbo::AbreEqualizador: abre_recurso(tui::TipoDeRecurso::Equalizador); return true;
      case tui::Verbo::AbreFavoritas: abre_recurso(tui::TipoDeRecurso::Favoritas); return true;
      case tui::Verbo::AbrePaleta: abre_recurso(tui::TipoDeRecurso::Comandos); return true;
      case tui::Verbo::AlternaFavorita:
        alterna_favorita_eleita();
        return true;
      case tui::Verbo::TocarASeguir: {
        const auto caminho_da_faixa = navegador.caminho_eleito();
        if (caminho_da_faixa.empty()) aviso_da_rede = "Escolha uma faixa local primeiro.";
        else aviso_da_rede = acoes.tocar_a_seguir(caminho_da_faixa)
            ? "Faixa em tocar a seguir. U mostra os pedidos."
            : "Esta faixa já aguarda em tocar a seguir.";
        return true;
      }
      case tui::Verbo::AbrePrioridades:
        painel_das_prioridades.aberto = true;
        painel_das_prioridades.aviso.clear();
        tui::atualiza_prioridades(painel_das_prioridades, tocador.prioridades());
        return true;
      case tui::Verbo::AbreCatalogo:
        digita = Digita::Lista;
        termo_em_curso.clear();
        return true;
      case tui::Verbo::BaixaTudo: {
        // TODAS as faixas da lista, e sómente d'esta secção: o `T` n'outro logar não
        // ha de encommendar cousa alguma por engano.
        if (navegador.secao() != tui::Secao::Lista) {
          aviso_da_rede = "isso sómente na lista do Spotify (I)";
          return true;
        }
        const std::string lista = navegador.nome_do_catalogo();
        std::size_t quantas = 0;
        for (const nucleo::FaixaDoCatalogo& faixa : navegador.faixas_do_catalogo()) {
          estaleiro.encommenda(encommenda_do_catalogo(faixa, lista));
          ++quantas;
        }
        aviso_da_rede = std::to_string(quantas) + " encommendadas";
        return true;
      }
      case tui::Verbo::AbreProcura:
        digita = Digita::Procura;
        termo_em_curso.clear();
        return true;
      case tui::Verbo::TrocaFonte: {
        // Troca-se OLHANDO a lista da rede, e sómente ahi: fóra d'ella o f diz
        // onde o gesto vale, em vez de mudar estado que não está á vista.
        if (navegador.secao() != tui::Secao::Rede) {
          aviso_da_rede = "a fonte troca-se na secção da rede (s)";
          return true;
        }
        fonte_da_busca = nucleo::proxima_fonte(fonte_da_busca);
        const nucleo::Fonte fonte = fonte_da_busca;
        const std::string termo = termo_da_rede;
        // Trocar de fonte NÃO apaga o termo: havendo um já buscado, re-busca-se
        // o MESMO na fonte nova, que é o que dá as tres listas para comparar.
        // Sem termo, muda só o cabeçalho, e busca alguma se dispara.
        if (termo.empty()) return true;
        if (fonte == nucleo::Fonte::Spotify) {
          trabalhador_da_busca.cancela();
          busca_no_catalogo(termo);
        } else {
          trabalhador_da_busca.pede(termo, fonte);
          aviso_da_rede = "a perguntar á rede...";
        }
        return true;
      }
      case tui::Verbo::ApagaFaixa: {
        const std::string qual = navegador.caminho_eleito();
        if (qual.empty()) {
          aviso_da_rede = "elege uma faixa primeiro";
          return true;
        }
        nucleo::Faixa d_ella;
        livraria.acha_por_caminho(qual, d_ella);
        titulo_em_causa = d_ella.titulo;
        digita = Digita::ConfirmaFaixa;
        return true;
      }
      case tui::Verbo::RenomeiaFaixa: {
        // O campo abre já com o titulo CORRENTE, que é o que o índice guarda:
        // o operador corrige uma lettra em vez de digitar o nome outra vez.
        const std::string qual = navegador.caminho_eleito();
        if (qual.empty()) {
          aviso_da_rede = "elege uma faixa primeiro";
          return true;
        }
        nucleo::Faixa d_ella;
        livraria.acha_por_caminho(qual, d_ella);
        digita = Digita::TituloOutro;
        termo_em_curso = d_ella.titulo;
        return true;
      }
      case tui::Verbo::AbreRois:
        navegador.mostra_rois();
        return true;
      case tui::Verbo::CriaRol:
        digita = Digita::NomeNovo;
        termo_em_curso.clear();
        return true;
      case tui::Verbo::RenomeiaRol:
        if (!navegador.nome_do_rol_eleito().empty()) {
          digita = Digita::NomeOutro;
          termo_em_curso = navegador.nome_do_rol_eleito();
        }
        return true;
      case tui::Verbo::ApagaRol:
        // PERGUNTA-SE. É o unico verbo d'esta obra que apaga cousa que o operador
        // fez á mão, e apagar sem perguntar é o que a tarefa proibe.
        if (!navegador.nome_do_rol_eleito().empty()) digita = Digita::Confirma;
        return true;
      case tui::Verbo::JuntaAoRol: {
        // A faixa eleita vae á lista CORRENTE. Fóra de uma lista não ha corrente, e
        // ahi diz-se o que falta em vez de se calar.
        const std::string qual = navegador.caminho_eleito();
        if (qual.empty())
          aviso_da_rede = "elege uma faixa primeiro";
        else if (!navegador.junta_ao_rol(qual))
          aviso_da_rede = "entra n'uma lista primeiro (P)";
        return true;
      }
      case tui::Verbo::RetiraDoRol:
        if (!navegador.retira_do_rol())
          aviso_da_rede = "isso sómente dentro de uma lista";
        return true;
      // O `K` e o `J` (issue #153) valem tambem no ACERVO, pela ordem propria
      // d'elle: era arbitrario moverem item de lista e não moverem faixa, que
      // o operador arruma as duas pelo mesmo gesto.
      case tui::Verbo::SobeNoRol:
        if (navegador.secao() == tui::Secao::Busca) {
          if (navegador.eleito() > 0)
            arruma_a_faixa(navegador.eleito(), navegador.eleito() - 1);
        } else {
          navegador.sobe_no_rol();
        }
        return true;
      case tui::Verbo::DesceNoRol:
        if (navegador.secao() == tui::Secao::Busca) {
          if (navegador.eleito() + 1 < navegador.vista().size())
            arruma_a_faixa(navegador.eleito(), navegador.eleito() + 1);
        } else {
          navegador.desce_no_rol();
        }
        return true;
      case tui::Verbo::Varre:
        // Uma varredura por vez, e não vinte: o fio da varredura toma o pedido e
        // apaga-o, donde carregar dez vezes no `r` durante uma varredura não
        // enfileira dez varreduras.
        if (trabalhador_da_varredura.concluiu()) trabalhador_da_varredura.pede();
        return true;
      case tui::Verbo::Entra: {
        // Na LISTA do Spotify, entrar é BAIXAR a eleita. A URL vae vazia, e a
        // aquisição busca o audio por si: é o casamento pela duração.
        if (navegador.ha_faixa_de_catalogo()) {
          estaleiro.encommenda(encommenda_do_catalogo(
              navegador.faixa_de_catalogo_eleita(), navegador.nome_do_catalogo()));
          return true;
        }
        // Na REDE, entrar é BAIXAR o achado eleito, pela encommenda que elle dá:
        // a URL e o que a fonte soube dizer (artista, album, titulo canonico,
        // ano, fonte). O achado comum dá o pedido só de URL, que é o de hoje; o
        // caminho_eleito segue vazio n'esta secção, para que endereço algum
        // cahia na fila do motor. Quem baixa é o estaleiro, como sempre.
        if (navegador.ha_achado()) {
          estaleiro.encommenda(
              nucleo::encommenda_do_achado(navegador.achado_eleito()));
          return true;
        }
        // O navegador diz SE era faixa; a decisão de tocar é d'esta funcção, que
        // é quem tem o tocador na mão.
        if (navegador.entra()) {
          std::vector<std::string> faixas_da_vista;
          std::size_t indice_da_faixa = 0;
          const auto caminho_escolhido = navegador.caminho_eleito();
          const int lista_mae = navegador.vista()[navegador.eleito()].lista_mae;
          for (const auto& linha : navegador.vista()) {
            // CABEÇALHO não é arquivo. A fila recebe só as filhas da playlist
            // escolhida; o nome da vizinha não entra no motor por accidente.
            if (navegador.secao() == tui::Secao::Rois && (linha.lista_mae == 0 || linha.lista_mae != lista_mae)) continue;
            if (linha.chave == caminho_escolhido) indice_da_faixa = faixas_da_vista.size();
            faixas_da_vista.push_back(linha.chave);
          }
          if (!acoes.tocar_lista(faixas_da_vista, indice_da_faixa))
            aviso_da_rede = "não se pôde tocar a faixa eleita";
        }
        return true;
      }
      default:
        cumprir(ordem, acoes, sahir, vigilia);
        if (sahir.load()) tela.Exit();
        return true;
    }
  };
  auto janella = ftxui::CatchEvent(pintor, [&](const ftxui::Event& tecla) {
    const bool tratado = trata_evento(tecla);
    if (comando_da_paleta) {
      const auto comando = *comando_da_paleta;
      comando_da_paleta.reset();
      trata_evento(comando);  // o MESMO caminho da tecla, já com o painel fechado
    }
    atualiza_correios();
    return tratado;
  });

  // O RELOGIO VISUAL só observa retratos e pede quadros. O som, o socket,
  // o MPRIS e as escutas têm cadencia propria, mesmo com o desenho congelado.
  servicos.inicia_batidas();
  std::thread relogio([&] {
    std::size_t cena_anterior = 0;
    while (!sahir.load()) {
      const auto cena = sessao_terminal.retrato();
      if (cena.geracao != cena_anterior) {
        cena_anterior = cena.geracao;
        tela.PostEvent(ftxui::Event::Custom);
      }
      const auto tamanho = ftxui::Terminal::Size();
      if (redimensionamento.atualiza(tamanho.dimx,tamanho.dimy) || redimensionamento.pulsa())
        tela.PostEvent(ftxui::Event::Custom);
      if (repete_lousa.exchange(false)) tela.PostEvent(ftxui::Event::Custom);
      const tui::Retracto retracto = retracto_do(tocador, projector);
      const std::vector<float> bandas = tocador.bandas();
      dinamica_do_espectro.avanca(bandas, retracto.mudo);
      // SÓMENTE quando o que se vê muda (issue #48), e SÓMENTE com olhos no
      // painel (issue #82): a vigilia governa o desenho e nada mais; os
      // serviços não dormem com o desenho, que a musica não pede platéa.
      // Ao acordar esquece-se a assignatura, porque o que mudou dormindo não
      // se pintou, e o primeiro quadro desperto ha de sahir completo.
      if (vigilia.acordou()) ultima_assignatura.clear();
      if (cena.visivel && vigilia.pede_batida()) {
        const nucleo::Andamento baixas = estaleiro.andamento();
        std::string agora = assignatura_do_visivel(
            tocador, nucleo::assinatura_das_baixas(baixas),
            mostra_letra.load(), trabalhador_da_varredura.concluiu(),
            correio.geracao() + correio_do_catalogo.geracao() +
                correio_da_playlist.geracao() +
                correio_da_onda.geracao() + correio_da_indexacao.geracao() +
                correio_da_contagem.geracao() + correio_da_varredura.geracao(),
            projector.rodando());
        for (const auto& registro : baixas.registros) {
          if (!nucleo::baixa_terminada(registro.estado)) {
            agora += ":hud:" + std::to_string(std::chrono::duration_cast<std::chrono::seconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count());
            break;
          }
        }
        agora += ":capas:" + std::to_string(galeria.revisao());
        if (redimensionamento.movendo() || galeria.tem_pedidos())
          agora += ":preparando:" + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::steady_clock::now().time_since_epoch()).count() / 80);
        const auto separacao = separador.retrato();
        agora += ":partes:" + std::to_string(separacao.versao);
        if (nucleo::separacao_ocupada(separacao.estado))
          agora += ":" + std::to_string(std::chrono::duration_cast<std::chrono::seconds>(
              std::chrono::steady_clock::now().time_since_epoch()).count());
        if (agora != ultima_assignatura) {
          ultima_assignatura = agora;
          tela.PostEvent(ftxui::Event::Custom);
        }
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(MILESIMOS_DO_QUADRO));
    }
  });

  // PEDE-SE O FOCO ao terminal (issue #82): com o modo 1004 elle manda
  // ESC [ I e ESC [ O a cada troca, e é d'esses avisos que a vigilia vive.
  // Liga-se antes do Loop e desliga-se logo depois, no mesmo assentar e
  // desfazer que o FTXUI pratica com o que é d'elle; aviso que chegue antes
  // do parser espera no buffer do tty, que o Install não descarta entrada.
  //
  // E PEDE-SE O RATO com elle (issue #95): o 1000 dá o botão a descer e a subir,
  // e o 1006 dá-os em SGR. O 1003 fica de fóra, e é esse o ponto da issue.
  std::cout << "\x1b[?1004h" << std::flush;
  alterna_rastreamento_do_rato(true);
  atualiza_correios();
  tela.Loop(janella);
  alterna_rastreamento_do_rato(false);
  std::cout << "\x1b[?1004l" << std::flush;
  sahir.store(true);  // a sahida pela tela tambem para o relogio
  separador.cancela();
  relogio.join();
  servicos.encerra_batidas();
  servicos.salva_escutas();
  servicos.salva_sessao();
  trabalhador_da_varredura.encerra();
  trabalhador_da_playlist.encerra();
  trabalhador_da_busca.encerra();
  trabalhador_do_catalogo.encerra();
  // Os fios de fundo esperam-se TODOS: elles têm referencia para bandeiras e para o
  // banco, que vivem nesta pilha. Deixar um solto é fio a ler memoria de quadro já
  // desfeito, e isso não perdoa.
  for (std::thread& fio : ao_fundo)
    if (fio.joinable()) fio.join();
  // A FALTA DECLARA-SE (issue #82): pediu-se o aviso de foco e aviso algum
  // veio na sessão inteira. Diz-se o FATO, e não a culpa, que saber se o
  // terminal é incapaz ou se ninguem trocou de foco não se pode; e diz-se
  // depois da tela, no stderr, como o relatorio dos requisitos se diz.
  // A telemetria da lousa distingue a substituição esperada durante arrasto
  // da perda verdadeira por falha permanente.
  if (lousa.substituidas() > 0)
    std::cerr << "mysong: " << lousa.substituidas()
              << " ordens intermediarias da lousa foram substituidas pela"
                 " vontade mais nova.\n";
  if (lousa.descartadas() > 0)
    std::cerr << "mysong: " << lousa.descartadas()
              << " ordens da lousa perderam-se por falha permanente de"
                 " escripta.\n";
  if (!vigilia.ha_noticia())
    std::cerr << "mysong: evento de foco nenhum veio nesta sessão; o relogio "
                 "nunca dormiu. Dentro do tmux, «set -g focus-events on» é o "
                 "que o faz chegar.\n";
  return 0;
}

// recusar_e_sahir, pinta a tela dos requisitos, espera tecla e sahe com codigo
// differente de zero. É a UNICA cousa que apparece havendo impedimento: o
// tocador não se ergue nem por um quadro, e por isso esta funcção não o chama.
// Aqui a espera de tecla fica, ao contrario do caminho do aviso: o programa não
// vae abrir de jeito nenhum, e a interrupção é a propria mensagem.
int recusar_e_sahir(const nucleo::Relatorio& relatorio) {
  // Fullscreen, e não Fit de altura alguma: a altura que um paragrafo pede só se
  // sabe DEPOIS de se saber a largura em que elle reflue, e nenhum ajuste
  // automatico o adivinha; com Fit, o quadro sahia cortado no pé e a nota do
  // limite perdia as ultimas linhas, que é justamente o que ella existe para
  // dizer. Tomando-se a tela toda, cabe tudo, e o pé deixa de ser sorte.
  auto tela = ftxui::ScreenInteractive::Fullscreen();
  tela.TrackMouse(false);  // idem: esta tela é a primeira que o operador vê
  auto pintor = ftxui::Renderer(
      [&relatorio] { return tui::elemento_dos_requisitos(relatorio); });
  auto quadro = ftxui::CatchEvent(pintor, [&](const ftxui::Event& tecla) {
    if (!tecla.is_character() && tecla != ftxui::Event::Return &&
        tecla != ftxui::Event::Escape)
      return false;
    tela.Exit();
    return true;
  });
  tela.Loop(quadro);
  // A tela cheia se desfaz ao sahir, e a mensagem iria com ella. Repete-se pois
  // o relatorio em texto, que fica no écran depois do programa: quem foi
  // installar o que falta ha de o ter debaixo dos olhos, e não de memoria.
  std::cerr << tui::texto_do_relatorio(relatorio);
  return 1;
}

// O CURL DA CASA. O libcurl ergue-se UMA vez, antes de fio algum: sem esta
// chamada a inicialização implicita corre dentro do primeiro curl_easy_init, e
// os dous obreiros da baixa podem chegar lá juntos. Que o curl de hoje tolere
// isso é accidente, e não garantia. Ergue-se AQUI, e não n'um dos tres modulos
// que o usam, porque aqui é que a Casa ergue o que é do processo inteiro; e por
// objecto, porque main() tem quatro sahidas e esquecer uma seria vasamento.
struct CurlDaCasa {
  CurlDaCasa() { (void)curl_global_init(CURL_GLOBAL_DEFAULT); }
  ~CurlDaCasa() { curl_global_cleanup(); }
  CurlDaCasa(const CurlDaCasa&) = delete;
  CurlDaCasa& operator=(const CurlDaCasa&) = delete;
};

}  // namespace

int main(int argc, char** argv) {
  const CurlDaCasa curl_da_casa;
  // A linha lê-se ANTES de a sonda correr. Quem pergunta a versão ou a ajuda
  // não está a abrir o tocador, e a recusa dos requisitos não lhe cabe: é o
  // que faz `mysong --versao` responder na machina sem a Nerd Font.
  const nucleo::Invocacao invocacao = nucleo::ler_linha(argc, argv);
  if (invocacao.modo == nucleo::Modo::Ajuda) {
    std::cout << nucleo::texto_da_ajuda();
    return 0;
  }
  if (invocacao.modo == nucleo::Modo::Versao) {
    std::cout << nucleo::texto_da_versao();
    return 0;
  }
  // DOUS, e não um: o codigo 1 já é o do impedimento de requisito, e dar o
  // mesmo aqui tiraria a script alguma o meio de distinguir a falta da fonte
  // do erro de escripta na opção.
  if (invocacao.modo == nucleo::Modo::Recusa) {
    std::cerr << invocacao.razao;
    return 2;
  }

  const nucleo::Relatorio relatorio =
      nucleo::sondar(nucleo::inquerito_do_systema());

  // OS AJUSTES, colhidos antes de tudo e UMA vez só: aqui não ha fio algum
  // erguido ainda, e ler variavel de ambiente com fios a correr é corrida. A
  // fila da linha de commando colhe-se no mesmo laço, que a bandeira do acervo
  // não é faixa e não ha de cahir na fila do tocador.
  std::vector<std::string> faixas;
  std::optional<std::string> acervo_pedido;
  for (int i = 1; i < argc; ++i)
    if (!nucleo::eh_acervo(argv[i], &acervo_pedido))
      faixas.emplace_back(argv[i]);
  const nucleo::Ajustes ajustes = nucleo::ajustes_do_systema(acervo_pedido);

  // O modo de diagnostico: texto puro, tela nenhuma, e codigo differente de
  // zero havendo impedimento, para que sirva de guarda em script. Queixa de
  // configuração NÃO muda esse codigo: arquivo velho não é requisito ausente.
  if (invocacao.modo == nucleo::Modo::Sonda) {
    std::cout << tui::texto_do_relatorio(relatorio);
    std::cout << api::texto_do_socket();
    std::cout << nucleo::texto_dos_ajustes(ajustes);
    // A LOUSA (issue #103) diz-se DEPOIS dos ajustes, e não na taboa dos
    // requisitos: o `ueberzugpp` não é requisito d'esta obra, e pol-o lá faria
    // o operador sem X11 ler «falta» de uma cousa que não lhe falta.
    const std::string versao_da_lousa = nucleo::versao_da_lousa();
    std::cout << nucleo::texto_da_lousa(
        nucleo::parecer_da_lousa(ajustes.lousa.valor, nucleo::ha_display(),
                                 !versao_da_lousa.empty()),
        versao_da_lousa);
    // O LETREIRO (issue #108) logo abaixo d'ella, que d'ella depende: diz
    // «Xirod, pango-view» de pé, e a razão deitado. Tambem fóra da taboa dos
    // requisitos, e pela mesma razão: a XIROD não tranca porta alguma.
    std::cout << nucleo::texto_do_letreiro(nucleo::parecer_do_letreiro(
        ajustes.lousa.valor, nucleo::ha_pango_view(),
        nucleo::ha_familia_da_marca()));
    return relatorio.ha_impedimento() ? 1 : 0;
  }

  // O modo da capa (issue #83): texto puro, tela nenhuma, e rede SÓ por esta
  // ordem. Varre-se ANTES, com a mesma Varredura da tela: o índice se
  // reconstroe a cada varredura por desenho, e caçar sobre índice velho
  // abriria arquivo já movido.
  if (invocacao.modo == nucleo::Modo::Capa) {
    const std::filesystem::path banco = caminho_do_indice();
    if (banco.empty()) {
      std::cerr << "mysong --capa: sem XDG_DATA_HOME nem HOME nao ha indice.\n";
      return 1;
    }
    nucleo::MemoriaDeCapas memoria(banco.parent_path() / "capas.sqlite3");
    if (!memoria.aberta()) {  // sem memoria toda corrida re-tentaria a rede
      std::cerr << "mysong --capa: a memoria de capas nao abriu ao lado do "
                   "indice.\n";
      return 1;
    }
    const std::filesystem::path acervo = ajustes.acervo.valor;
    std::cout << "a varrer " << acervo.string() << "..." << std::endl;
    {
      nucleo::Varredura varredura(banco, {acervo});
      while (varredura.passo()) {
      }
    }
    nucleo::Biblioteca livraria(banco);
    const std::vector<nucleo::Faixa> fila = livraria.busca_faixa("");
    std::cout << "a caçar capa para " << fila.size() << " faixas (uma "
              << "requisição por segundo)..." << std::endl;
    const nucleo::SommaDaCaca somma = nucleo::caca_capas(
        fila, &memoria, nucleo::consulta_mb_com_estado,
        [](const nucleo::Faixa& faixa, nucleo::CacaDeCapa desfecho) {
          // Linha só para o que muda ou pede olho: mil «já tinha» seriam
          // ruido, e essas vão contadas na somma do remate.
          if (desfecho == nucleo::CacaDeCapa::JaTinha ||
              desfecho == nucleo::CacaDeCapa::JaProcurada)
            return;
          std::cout << faixa.artista << " - " << faixa.titulo << ": "
                    << nucleo::palavra_da_caca(desfecho) << std::endl;
        });
    std::cout << somma.embutidas << " embutidas · " << somma.ja_tinham
              << " já tinham · " << somma.ja_procuradas << " já procuradas · "
              << somma.duvidosas << " duvidosas · " << somma.sem_capa
              << " sem capa · " << somma.fora_do_alcance
              << " fóra do alcance · " << somma.falhas << " falhas\n";
    if (somma.parou_por_recuo)
      std::cerr << "o servidor pediu recuo: a corrida parou; o resto fica "
                   "para a proxima.\n";
    return somma.parou_por_recuo ? 1 : 0;
  }

  if (relatorio.ha_impedimento()) {
    // Sem terminal não se ergue tela alguma: quem redirigiu a sahida a arquivo
    // receberia lixo de escape e nenhuma tecla poderia dar. Vae o texto ao
    // stderr, que é onde o diagnostico se procura, e sahe-se.
    if (isatty(STDOUT_FILENO) == 0) {
      std::cerr << tui::texto_do_relatorio(relatorio);
      return 1;
    }
    return recusar_e_sahir(relatorio);
  }

  // O aviso NÃO interrompe: escreve-se e o tocador sobe. Tecla alguma se pede,
  // porque ella se pediria em toda abertura, e o que se aperta todo dia
  // aprende-se a apertar sem ler.
  const std::string avisos = tui::texto_dos_avisos(relatorio);
  if (!avisos.empty()) std::cerr << avisos;

  // A fila vem da linha de commando, que ler_linha já separou das opções: é
  // assim que uma faixa entra por `mysong caminho.mp3 outro.mp3`.
  return erguer_tocador(invocacao.faixas, ajustes);
}

// ══════════════════════════════════════════════════════════════════════════
//   Da lavra do eminente Doutor BRAGA US, Professor de Sciências Mathemáticas
//   e Geómetra desta Casa. Manuscripto lavrado no Anno da Graça de MDCCCXCVIII.
//, Braga Us ✒
// ══════════════════════════════════════════════════════════════════════════
