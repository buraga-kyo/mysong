#include "nucleo/equalizador.hpp"
#include <algorithm>
#include <sstream>
namespace mysong::nucleo {
const std::vector<CurvaDoEqualizador>& curvas_do_equalizador() {
  static const std::vector<CurvaDoEqualizador> curvas{
      {"plano", "Plano", {}},
      {"rock", "Rock", {5,4,2,-1,-2,2,4,5,5,5}},
      {"pop", "Pop", {-1,2,4,5,4,1,-1,-1,1,2}},
      {"jazz", "Jazz", {3,4,2,1,-1,-1,1,2,3,4}},
      {"voz", "Voz", {-3,-1,2,4,4,3,1,-1,-2,-3}},
      {"graves", "Reforço de graves", {8,6,4,2,0,0,0,0,0,0}},
      {"agudos", "Reforço de agudos", {0,0,0,0,0,1,3,5,6,7}},
      {"acustico", "Acústico", {3,3,2,0,1,2,3,3,2,1}}};
  return curvas;
}
bool ganhos_validos(const GanhosDoEqualizador& ganhos) {
  return std::all_of(ganhos.begin(), ganhos.end(), [](int ganho) { return ganho >= -12 && ganho <= 12; });
}
std::string grafo_do_equalizador(const GanhosDoEqualizador& ganhos) {
  if (!ganhos_validos(ganhos)) return {};
  const int maior_reforco = std::max(0, *std::max_element(ganhos.begin(), ganhos.end()));
  std::string grafo = "volume=" + std::to_string(-maior_reforco) + "dB";
  for (std::size_t indice_da_banda = 0; indice_da_banda < ganhos.size(); ++indice_da_banda)
    if (ganhos[indice_da_banda] != 0)
      grafo += ",equalizer=f=" + std::to_string(FREQUENCIAS_DO_EQUALIZADOR[indice_da_banda]) +
               ":t=q:w=1:g=" + std::to_string(ganhos[indice_da_banda]);
  return grafo + ",alimiter=limit=0.95:level=false";
}
std::string guarda_ganhos(const GanhosDoEqualizador& ganhos) {
  std::string texto;
  for (const int ganho : ganhos) { if (!texto.empty()) texto += ' '; texto += std::to_string(ganho); }
  return texto;
}
bool le_ganhos(std::string_view texto, GanhosDoEqualizador* ganhos) {
  std::istringstream entrada{std::string(texto)};
  GanhosDoEqualizador lidos{};
  for (auto& ganho : lidos) if (!(entrada >> ganho)) return false;
  entrada >> std::ws;
  if (!entrada.eof() || !ganhos_validos(lidos)) return false;
  *ganhos = lidos;
  return true;
}
}
