#include "aplicacao/sessao.hpp"
#include "api/jsonzinho.hpp"
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <numeric>
#include <sstream>
#include <unistd.h>

namespace mysong::aplicacao {
namespace {
std::string indices_em_json(const std::vector<std::size_t>& indices) {
  std::string texto = "[";
  for (const auto indice_da_faixa : indices) {
    if (texto.size() > 1) texto += ',';
    texto += std::to_string(indice_da_faixa);
  }
  return texto + "]";
}
std::string segundos_em_json(double segundos) {
  std::ostringstream texto;
  texto.imbue(std::locale::classic());
  texto << std::setprecision(std::numeric_limits<double>::max_digits10) << segundos;
  return texto.str();
}
bool indice_valido(double numero) {
  return std::isfinite(numero) && numero >= 0 && numero <= FAIXAS_DA_SESSAO_NO_MAXIMO &&
         std::floor(numero) == numero;
}
}
std::string escreve_sessao(const nucleo::EstadoDaSessao& estado) {
  if (!nucleo::estado_da_sessao_valido(estado) || estado.fila.faixas.size() > FAIXAS_DA_SESSAO_NO_MAXIMO)
    return {};
  std::string faixas = "[";
  for (const auto& caminho : estado.fila.faixas) {
    if (faixas.size() > 1) faixas += ',';
    faixas += api::texto(caminho);
    if (faixas.size() > BYTES_DA_SESSAO_NO_MAXIMO) return {};
  }
  api::Objecto texto;
  texto.par("versao", "1").par("faixas", faixas + "]")
      .par("indice", std::to_string(estado.fila.indice))
      .par("embaralhado", api::booleano(estado.fila.embaralhado))
      .par("repetir", api::texto(nucleo::nome_da_repeticao(estado.fila.repeticao)))
      .par("ordem", indices_em_json(estado.fila.ordem))
      .par("prioridades", indices_em_json(estado.fila.prioridades))
      .par("origem", estado.fila.origem ? std::to_string(*estado.fila.origem) : "null")
      .par("posicao", segundos_em_json(estado.posicao))
      .par("duracao", segundos_em_json(estado.duracao));
  auto resultado = texto.fecha() + "\n";
  return resultado.size() <= BYTES_DA_SESSAO_NO_MAXIMO ? resultado : std::string{};
}
std::optional<nucleo::EstadoDaSessao> interpreta_sessao(std::string_view texto, std::string* razao) {
  if (razao) razao->clear();
  const auto recusa = [razao](const std::string& motivo) -> std::optional<nucleo::EstadoDaSessao> {
    if (razao) *razao = motivo;
    return std::nullopt;
  };
  if (texto.size() > BYTES_DA_SESSAO_NO_MAXIMO) return recusa("sessão excede quatro MiB");
  const auto mensagem = api::analysa(texto);
  if (!mensagem.valida) return recusa("sessão não contém JSON valido: " + mensagem.razao);
  const auto* versao = mensagem.acha("versao");
  if (!versao || versao->typo != api::Typo::Numero || versao->numero != 1)
    return recusa("versão da sessão ausente ou desconhecida");
  const auto* faixas = mensagem.acha("faixas");
  const auto* indice = mensagem.acha("indice");
  const auto* embaralhado = mensagem.acha("embaralhado");
  const auto* repetir = mensagem.acha("repetir");
  const auto* origem = mensagem.acha("origem");
  const auto* posicao = mensagem.acha("posicao");
  const auto* duracao = mensagem.acha("duracao");
  if (!faixas || faixas->typo != api::Typo::Vector || !faixas->numeros.empty() ||
      faixas->itens.size() > FAIXAS_DA_SESSAO_NO_MAXIMO ||
      !indice || indice->typo != api::Typo::Numero || !indice_valido(indice->numero) ||
      !embaralhado || embaralhado->typo != api::Typo::Booleano ||
      !repetir || repetir->typo != api::Typo::Texto || !origem ||
      !posicao || posicao->typo != api::Typo::Numero ||
      !duracao || duracao->typo != api::Typo::Numero)
    return recusa("campos da sessão ausentes ou de typo invalido");
  nucleo::EstadoDaSessao estado;
  estado.fila.faixas = faixas->itens;
  estado.fila.indice = static_cast<std::size_t>(indice->numero);
  estado.fila.embaralhado = embaralhado->booleano;
  if (repetir->texto == "uma") estado.fila.repeticao = nucleo::Repeticao::Uma;
  else if (repetir->texto == "todas") estado.fila.repeticao = nucleo::Repeticao::Todas;
  else if (repetir->texto != "nenhuma") return recusa("modo de repetição desconhecido");
  if (origem->typo == api::Typo::Numero && indice_valido(origem->numero))
    estado.fila.origem = static_cast<std::size_t>(origem->numero);
  else if (origem->typo != api::Typo::Nulo) return recusa("origem da prioridade invalida");
  for (const auto& chave : {"ordem", "prioridades"}) {
    const auto* valores = mensagem.acha(chave);
    if (!valores || valores->typo != api::Typo::Vector || !valores->itens.empty() ||
        valores->numeros.size() > FAIXAS_DA_SESSAO_NO_MAXIMO)
      return recusa("assentos da sessão precisam ser vectores de numeros");
    auto& destino = std::string_view(chave) == "ordem" ? estado.fila.ordem : estado.fila.prioridades;
    for (const double valor : valores->numeros) {
      if (!indice_valido(valor)) return recusa("assento fraccionario ou fóra de faixa");
      destino.push_back(static_cast<std::size_t>(valor));
    }
  }
  estado.posicao = posicao->numero;
  estado.duracao = duracao->numero;
  if (!nucleo::estado_da_sessao_valido(estado)) return recusa("percurso ou posição da sessão invalidos");
  for (const auto& caminho : estado.fila.faixas)
    if (!std::filesystem::path(caminho).is_absolute()) return recusa("sessão contém caminho relativo");
  return estado;
}

nucleo::EstadoDaSessao retira_arquivos_ausentes(nucleo::EstadoDaSessao estado,
                                               const ArquivoDisponivel& disponivel) {
  // Só recebe estado já validado. O mapa liga cada assento antigo ao novo;
  // nullopt representa arquivo ausente. Não se procura pelo nome, pois a
  // lista pode conter deliberadamente a mesma musica em dous assentos.
  if (!nucleo::estado_da_sessao_valido(estado)) return {};
  nucleo::EstadoDaSessao resultado;
  resultado.fila.embaralhado = estado.fila.embaralhado;
  resultado.fila.repeticao = estado.fila.repeticao;
  std::vector<std::optional<std::size_t>> mapa(estado.fila.faixas.size());
  for (std::size_t indice_antigo = 0; indice_antigo < mapa.size(); ++indice_antigo)
    if (disponivel(estado.fila.faixas[indice_antigo])) {
      mapa[indice_antigo] = resultado.fila.faixas.size();
      resultado.fila.faixas.push_back(estado.fila.faixas[indice_antigo]);
    }
  if (resultado.fila.faixas.empty()) return resultado;
  for (const auto indice_antigo : estado.fila.ordem)
    if (mapa[indice_antigo]) resultado.fila.ordem.push_back(*mapa[indice_antigo]);
  for (const auto indice_antigo : estado.fila.prioridades)
    if (mapa[indice_antigo]) resultado.fila.prioridades.push_back(*mapa[indice_antigo]);
  if (mapa[estado.fila.indice]) {
    resultado.fila.indice = *mapa[estado.fila.indice];
    resultado.posicao = estado.posicao;
    resultado.duracao = estado.duracao;
    if (estado.fila.origem && mapa[*estado.fila.origem])
      resultado.fila.origem = *mapa[*estado.fila.origem];
  } else if (estado.fila.origem && mapa[*estado.fila.origem]) {
    // Sumiu a prioridade em curso: volta á origem pausada, no começo, sem
    // consumir o pedido seguinte nem inventar posição d'outra musica.
    resultado.fila.indice = *mapa[*estado.fila.origem];
  } else {
    auto percurso = estado.fila.ordem;
    if (!estado.fila.embaralhado) {
      percurso.resize(mapa.size());
      std::iota(percurso.begin(), percurso.end(), std::size_t{0});
    }
    const auto corrente = std::find(percurso.begin(), percurso.end(), estado.fila.indice);
    const auto posicao_no_percurso = static_cast<std::size_t>(corrente - percurso.begin());
    for (std::size_t distancia = 1; distancia <= percurso.size(); ++distancia) {
      const auto candidato = percurso[(posicao_no_percurso + distancia) % percurso.size()];
      if (mapa[candidato]) { resultado.fila.indice = *mapa[candidato]; break; }
    }
  }
  return resultado;
}

std::optional<nucleo::EstadoDaSessao> le_sessao(const std::filesystem::path& arquivo,
                                             std::string* razao) {
  if (razao) razao->clear();
  std::error_code erro;
  if (!std::filesystem::exists(arquivo, erro) && !erro) return std::nullopt;
  if (erro || !std::filesystem::is_regular_file(arquivo, erro)) {
    if (razao) *razao = "não foi possível ler o arquivo da sessão";
    return std::nullopt;
  }
  std::ifstream entrada(arquivo, std::ios::binary);
  if (!entrada) { if (razao) *razao = "não foi possível abrir a sessão"; return std::nullopt; }
  std::string texto(BYTES_DA_SESSAO_NO_MAXIMO + 1, '\0');
  entrada.read(texto.data(), static_cast<std::streamsize>(texto.size()));
  texto.resize(static_cast<std::size_t>(entrada.gcount()));
  if (entrada.bad()) { if (razao) *razao = "falha durante a leitura da sessão"; return std::nullopt; }
  auto estado = interpreta_sessao(texto, razao);
  if (!estado) return std::nullopt;
  return retira_arquivos_ausentes(std::move(*estado), [](const std::string& caminho) {
    std::error_code erro_do_arquivo;
    return std::filesystem::is_regular_file(caminho, erro_do_arquivo) && !erro_do_arquivo;
  });
}

bool grava_sessao(const std::filesystem::path& arquivo, nucleo::EstadoDaSessao estado,
                   std::string* razao) {
  if (razao) razao->clear();
  const auto recusa = [razao](const std::string& motivo) {
    if (razao) *razao = motivo;
    return false;
  };
  if (arquivo.empty()) return recusa("caminho do arquivo da sessão vazio");
  // A lista pode ter vindo da linha de commando com caminhos relativos.
  // Fixa-os no directorio d'esta corrida para que outro cwd não mude a musica.
  for (auto& caminho : estado.fila.faixas) {
    if (caminho.empty()) return recusa("caminho de faixa vazio");
    std::error_code erro;
    const auto absoluto = std::filesystem::absolute(caminho, erro);
    if (erro) return recusa("não foi possível resolver caminho da faixa");
    caminho = absoluto.lexically_normal().string();
  }
  const auto texto = escreve_sessao(estado);
  if (texto.empty()) return recusa("sessão invalida ou grande demais para gravar");
  std::error_code erro;
  if (!arquivo.parent_path().empty()) std::filesystem::create_directories(arquivo.parent_path(), erro);
  if (erro) return recusa("não foi possível criar a pasta da sessão: " + erro.message());
  struct Temporario {
    std::vector<char> caminho;
    int descritor = -1;
    bool criado = false;
    bool publicado = false;
    ~Temporario() {
      if (descritor >= 0) ::close(descritor);
      if (criado && !publicado) ::unlink(caminho.data());
    }
  } temporario;
  const auto molde = arquivo.string() + ".XXXXXX";
  temporario.caminho.assign(molde.begin(), molde.end());
  temporario.caminho.push_back('\0');
  temporario.descritor = ::mkstemp(temporario.caminho.data());
  if (temporario.descritor < 0) return recusa("não foi possível criar a sessão temporaria");
  temporario.criado = true;
  std::size_t bytes_gravados = 0;
  while (bytes_gravados < texto.size()) {
    const auto quantidade = ::write(temporario.descritor, texto.data() + bytes_gravados, texto.size() - bytes_gravados);
    if (quantidade < 0 && errno == EINTR) continue;
    if (quantidade <= 0) return recusa("falha ao escrever a sessão temporaria");
    bytes_gravados += static_cast<std::size_t>(quantidade);
  }
  if (::fsync(temporario.descritor) != 0) return recusa("não foi possível sincronizar a sessão");
  const int resultado_do_fecho = ::close(temporario.descritor);
  temporario.descritor = -1;
  if (resultado_do_fecho != 0) return recusa("não foi possível fechar a sessão temporaria");
  if (::rename(temporario.caminho.data(), arquivo.c_str()) != 0)
    return recusa("não foi possível substituir a sessão anterior");
  temporario.publicado = true;
  return true;
}

bool prepara_reproducao(nucleo::Tocador& tocador, const std::vector<std::string>& argumentos,
                         const std::filesystem::path& arquivo, bool habilitada, std::string* razao) {
  if (razao) razao->clear();
  if (!argumentos.empty()) {
    for (const auto& caminho : argumentos) tocador.junta(caminho);
    return tocador.tocar_corrente();
  }
  if (!habilitada) return true;
  std::string motivo_da_leitura;
  auto estado = le_sessao(arquivo, &motivo_da_leitura);
  if (!estado) {
    if (razao) *razao = motivo_da_leitura;
    return motivo_da_leitura.empty();
  }
  if (!tocador.restaura_sessao(std::move(*estado))) {
    if (razao) *razao = "o tocador recusou a sessão recuperada";
    return false;
  }
  return true;
}
}
