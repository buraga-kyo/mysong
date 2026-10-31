#pragma once
#include "nucleo/tocador.hpp"
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace mysong::aplicacao {
// TRACTADO DO ARQUIVO DA SESSÃO.
// A fila valida o percurso; esta peça enquadra-o em arquivo versionado, limita
// sua leitura e remapeia assentos quando arquivos sumiram. Não abre motor.
inline constexpr std::size_t BYTES_DA_SESSAO_NO_MAXIMO = 4 * 1024 * 1024;
inline constexpr std::size_t FAIXAS_DA_SESSAO_NO_MAXIMO = 10000;
using ArquivoDisponivel = std::function<bool(const std::string&)>;
std::string escreve_sessao(const nucleo::EstadoDaSessao& estado);
std::optional<nucleo::EstadoDaSessao> interpreta_sessao(std::string_view texto, std::string* razao);
// Função pura quando recebe aferidor de mentira. A ausência de arquivos não é
// corrupção: remove-os, remapeia ordem e prioridades e escolhe eleição valida.
nucleo::EstadoDaSessao retira_arquivos_ausentes(nucleo::EstadoDaSessao estado,
                                               const ArquivoDisponivel& disponivel);
std::optional<nucleo::EstadoDaSessao> le_sessao(const std::filesystem::path& arquivo,
                                             std::string* razao);
// O temporario nasce no MESMO directorio e com modo 0600. Só substitue o
// destino depois de escrever tudo e sincronizar. Falha anterior ao rename
// conserva a sessão velha e remove o temporario que esta chamada criou.
bool grava_sessao(const std::filesystem::path& arquivo, nucleo::EstadoDaSessao estado,
                   std::string* razao);
// A precedencia da linha de commando vive aqui, não na TUI. Com argumentos
// não lê sessão alguma; sem argumentos restaura pausada, se habilitada.
bool prepara_reproducao(nucleo::Tocador& tocador, const std::vector<std::string>& argumentos,
                         const std::filesystem::path& arquivo, bool habilitada, std::string* razao);
}
