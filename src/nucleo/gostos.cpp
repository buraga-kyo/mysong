#include "nucleo/gostos.hpp"
#include <sqlite3.h>
#include <memory>
namespace mysong::nucleo {
namespace {
using Instrucao = std::unique_ptr<sqlite3_stmt, decltype(&sqlite3_finalize)>;
Instrucao prepara(sqlite3* banco, const char* sql) {
  sqlite3_stmt* instrucao = nullptr;
  if (banco) sqlite3_prepare_v2(banco, sql, -1, &instrucao, nullptr);
  return Instrucao(instrucao, sqlite3_finalize);
}
void vincula(sqlite3_stmt* instrucao, int coluna, const std::string& texto) {
  sqlite3_bind_text(instrucao, coluna, texto.c_str(), static_cast<int>(texto.size()), SQLITE_TRANSIENT);
}
std::string coluna(sqlite3_stmt* instrucao, int indice) {
  const auto* valor = sqlite3_column_text(instrucao, indice);
  return valor ? reinterpret_cast<const char*>(valor) : "";
}
bool normaliza(Faixa* faixa) {
  if (faixa->caminho.empty() || faixa->caminho.size() > 16384 ||
      faixa->caminho.find('\0') != std::string::npos) return false;
  std::error_code erro;
  const auto caminho = std::filesystem::absolute(faixa->caminho, erro);
  if (erro) return false;
  faixa->caminho = caminho.lexically_normal().string();
  if (faixa->titulo.empty()) faixa->titulo = caminho.stem().string();
  return true;
}
}
GostosDoUsuario::GostosDoUsuario(const std::filesystem::path& arquivo) {
  std::error_code erro_da_pasta;
  if (!arquivo.parent_path().empty()) std::filesystem::create_directories(arquivo.parent_path(), erro_da_pasta);
  if (erro_da_pasta) { erro_ = "não foi possível criar a pasta dos gostos"; return; }
  if (sqlite3_open_v2(arquivo.c_str(), &banco_, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX,
                      nullptr) != SQLITE_OK) {
    erro_ = "não foi possível abrir o banco dos gostos";
    if (banco_) sqlite3_close(banco_);
    banco_ = nullptr; return;
  }
  std::filesystem::permissions(arquivo, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
                               std::filesystem::perm_options::replace, erro_da_pasta);
  sqlite3_busy_timeout(banco_, 1000);
  if (!executa("PRAGMA journal_mode=WAL; CREATE TABLE IF NOT EXISTS favoritas("
                "ordem INTEGER PRIMARY KEY AUTOINCREMENT,caminho TEXT NOT NULL UNIQUE,"
                "titulo TEXT NOT NULL,artista TEXT NOT NULL,album TEXT NOT NULL);"
                "CREATE TABLE IF NOT EXISTS preferencias(chave TEXT PRIMARY KEY,valor TEXT NOT NULL);")) {
    sqlite3_close(banco_); banco_ = nullptr;
  }
}
GostosDoUsuario::~GostosDoUsuario() { if (banco_) sqlite3_close(banco_); }
bool GostosDoUsuario::executa(const char* sql) {
  if (banco_ && sqlite3_exec(banco_, sql, nullptr, nullptr, nullptr) == SQLITE_OK) return true;
  erro_ = banco_ ? sqlite3_errmsg(banco_) : "banco dos gostos indisponivel";
  return false;
}
std::string GostosDoUsuario::erro() const { std::lock_guard<std::mutex> chave(tranca_); return erro_; }
std::uint64_t GostosDoUsuario::revisao() const { std::lock_guard<std::mutex> chave(tranca_); return revisao_; }
bool GostosDoUsuario::marca_trancada(const Faixa& faixa, bool marcada) {
  auto instrucao = prepara(banco_, marcada
      ? "INSERT INTO favoritas(caminho,titulo,artista,album) VALUES(?,?,?,?) ON CONFLICT(caminho) DO UPDATE SET titulo=excluded.titulo,artista=excluded.artista,album=excluded.album"
      : "DELETE FROM favoritas WHERE caminho=?");
  if (!instrucao) { erro_ = "não foi possível preparar a alteração da favorita"; return false; }
  vincula(instrucao.get(), 1, faixa.caminho);
  if (marcada) {
    vincula(instrucao.get(), 2, faixa.titulo); vincula(instrucao.get(), 3, faixa.artista);
    vincula(instrucao.get(), 4, faixa.album);
  }
  if (sqlite3_step(instrucao.get()) != SQLITE_DONE) { erro_ = sqlite3_errmsg(banco_); return false; }
  return true;
}
bool GostosDoUsuario::marca_favorita(Faixa faixa, bool marcada) {
  std::lock_guard<std::mutex> chave(tranca_);
  erro_.clear();
  if (!normaliza(&faixa)) { erro_ = "caminho de favorita invalido"; return false; }
  if (!marca_trancada(faixa, marcada)) return false;
  ++revisao_; return true;
}
std::optional<bool> GostosDoUsuario::alterna_favorita(Faixa faixa) {
  std::lock_guard<std::mutex> chave(tranca_);
  erro_.clear();
  if (!normaliza(&faixa)) { erro_ = "caminho de favorita invalido"; return std::nullopt; }
  if (!executa("BEGIN IMMEDIATE")) return std::nullopt;
  bool estava_marcada = false;
  bool leu = false;
  {
    auto consulta = prepara(banco_, "SELECT 1 FROM favoritas WHERE caminho=?");
    if (consulta) {
      vincula(consulta.get(), 1, faixa.caminho);
      const int resultado = sqlite3_step(consulta.get());
      leu = resultado == SQLITE_ROW || resultado == SQLITE_DONE;
      estava_marcada = resultado == SQLITE_ROW;
    }
  }
  if (!leu || !marca_trancada(faixa, !estava_marcada) || !executa("COMMIT")) {
    executa("ROLLBACK");
    if (erro_.empty()) erro_ = "não foi possível alternar a favorita";
    return std::nullopt;
  }
  ++revisao_; return !estava_marcada;
}
std::vector<Faixa> GostosDoUsuario::favoritas() const {
  std::lock_guard<std::mutex> chave(tranca_);
  std::vector<Faixa> resultado;
  auto consulta = prepara(banco_, "SELECT caminho,titulo,artista,album FROM favoritas ORDER BY ordem DESC");
  if (!consulta) { erro_ = "não foi possível consultar favoritas"; return resultado; }
  int estado = SQLITE_OK;
  while ((estado = sqlite3_step(consulta.get())) == SQLITE_ROW) {
    Faixa faixa;
    faixa.caminho = coluna(consulta.get(), 0); faixa.titulo = coluna(consulta.get(), 1);
    faixa.artista = coluna(consulta.get(), 2); faixa.album = coluna(consulta.get(), 3);
    resultado.push_back(std::move(faixa));
  }
  if (estado != SQLITE_DONE) erro_ = sqlite3_errmsg(banco_);
  return resultado;
}
std::string GostosDoUsuario::preferencia(const std::string& chave, const std::string& padrao) const {
  std::lock_guard<std::mutex> guarda(tranca_);
  auto consulta = prepara(banco_, "SELECT valor FROM preferencias WHERE chave=?");
  if (!consulta) return padrao;
  vincula(consulta.get(), 1, chave);
  return sqlite3_step(consulta.get()) == SQLITE_ROW ? coluna(consulta.get(), 0) : padrao;
}
bool GostosDoUsuario::guarda_preferencia(const std::string& chave, const std::string& valor) {
  std::lock_guard<std::mutex> guarda(tranca_);
  auto instrucao = prepara(banco_, "INSERT INTO preferencias(chave,valor) VALUES(?,?) ON CONFLICT(chave) DO UPDATE SET valor=excluded.valor");
  if (!instrucao) { erro_ = "não foi possível preparar a preferencia"; return false; }
  vincula(instrucao.get(), 1, chave); vincula(instrucao.get(), 2, valor);
  if (sqlite3_step(instrucao.get()) != SQLITE_DONE) { erro_ = sqlite3_errmsg(banco_); return false; }
  ++revisao_; return true;
}
bool GostosDoUsuario::muda_caminho(const std::string& anterior, Faixa nova) {
  std::lock_guard<std::mutex> guarda(tranca_);
  Faixa antiga; antiga.caminho = anterior;
  if (!normaliza(&antiga) || !normaliza(&nova) || !executa("BEGIN IMMEDIATE")) return false;
  auto altera = prepara(banco_, "UPDATE OR REPLACE favoritas SET caminho=?,titulo=?,artista=?,album=? WHERE caminho=?");
  if (!altera) { executa("ROLLBACK"); return false; }
  vincula(altera.get(), 1, nova.caminho); vincula(altera.get(), 2, nova.titulo);
  vincula(altera.get(), 3, nova.artista); vincula(altera.get(), 4, nova.album); vincula(altera.get(), 5, antiga.caminho);
  if (sqlite3_step(altera.get()) != SQLITE_DONE || !executa("COMMIT")) { executa("ROLLBACK"); return false; }
  ++revisao_; return true;
}
}
