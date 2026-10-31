#pragma once
#include <array>
#include <string>
#include <string_view>
#include <vector>
namespace mysong::nucleo {
using GanhosDoEqualizador = std::array<int, 10>;
inline constexpr std::array<int, 10> FREQUENCIAS_DO_EQUALIZADOR{70, 180, 320, 600, 1000, 3000, 6000, 12000, 14000, 16000};
struct CurvaDoEqualizador { std::string_view chave, nome; GanhosDoEqualizador ganhos; };
const std::vector<CurvaDoEqualizador>& curvas_do_equalizador();
bool ganhos_validos(const GanhosDoEqualizador& ganhos);
// Grafo só de numeros validados. Uma atenuação anterior aos filtros deixa
// folga para os reforços; o limitador final contém picos sem mexer no systema.
std::string grafo_do_equalizador(const GanhosDoEqualizador& ganhos);
std::string guarda_ganhos(const GanhosDoEqualizador& ganhos);
bool le_ganhos(std::string_view texto, GanhosDoEqualizador* ganhos);
}
