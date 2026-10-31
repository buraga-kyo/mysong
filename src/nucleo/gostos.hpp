#pragma once
#include "nucleo/biblioteca.hpp"
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
struct sqlite3;
namespace mysong::nucleo {
// TRACTADO DOS GOSTOS DO OPERADOR.
// Banco proprio: reconstruir o índice não apaga favoritas nem preferencias.
// Caminho é a identidade da favorita. A transacção do alternar impede que dous
// clientes leiam o mesmo estado e gravem ambos o contrario como uma só mudança.
class GostosDoUsuario {
 public:
  explicit GostosDoUsuario(const std::filesystem::path& arquivo);
  ~GostosDoUsuario();
  GostosDoUsuario(const GostosDoUsuario&) = delete;
  GostosDoUsuario& operator=(const GostosDoUsuario&) = delete;
  std::string erro() const;
  std::optional<bool> alterna_favorita(Faixa faixa);
  bool marca_favorita(Faixa faixa, bool marcada);
  std::vector<Faixa> favoritas() const;
  bool muda_caminho(const std::string& anterior, Faixa nova);
  std::string preferencia(const std::string& chave, const std::string& padrao = {}) const;
  bool guarda_preferencia(const std::string& chave, const std::string& valor);
  std::uint64_t revisao() const;
 private:
  bool marca_trancada(const Faixa& faixa, bool marcada);
  bool executa(const char* sql);
  mutable std::mutex tranca_;
  sqlite3* banco_ = nullptr;
  mutable std::string erro_;
  std::uint64_t revisao_ = 0;
};
}
