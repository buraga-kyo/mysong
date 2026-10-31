#include "tui/carregamento.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace mysong::tui {
Quadro quadro_do_carregamento(std::size_t largura, std::size_t altura,
                              std::size_t passo) {
  Quadro quadro;
  quadro.largura = std::min<std::size_t>(largura, 256);
  quadro.altura = std::min<std::size_t>(altura, 128);
  if (quadro.largura == 0 || quadro.altura == 0) return quadro;
  quadro.celulas.resize(quadro.largura * quadro.altura);
  const std::string caracteres = ".:01+*";
  // Rastros deterministas: cada columna tem velocidade e comprimento seus,
  // mas nenhuma guarda memoria de outro tamanho de janella.
  for (std::size_t indice_da_coluna = 0; indice_da_coluna < quadro.largura; indice_da_coluna += 3) {
    const auto cabeca = (passo / (1 + indice_da_coluna % 3) + indice_da_coluna * 7) % (quadro.altura + 7);
    for (std::size_t indice_do_rastro = 0; indice_do_rastro < 5; ++indice_do_rastro) {
      if (cabeca < indice_do_rastro || cabeca - indice_do_rastro >= quadro.altura) continue;
      auto& cella = quadro.celulas[(cabeca - indice_do_rastro) * quadro.largura + indice_da_coluna];
      cella.glifo = caracteres[(passo + indice_da_coluna + indice_do_rastro) % caracteres.size()];
      cella.tinta = tokens::rgb(indice_do_rastro == 0 ? tokens::data5 : tokens::v400);
      cella.pinta = true;
    }
  }
  // Um toro inclinado, sombreado pela profundidade. A proporção 2:1 compensa
  // as cellas altas do terminal; cabe tambem na miniatura de oito por tres.
  std::vector<double> profundidades(quadro.celulas.size(), -std::numeric_limits<double>::infinity());
  const double giro = static_cast<double>(passo % 10000) * 0.075;
  const double escala = std::min(static_cast<double>(quadro.largura) / 6.0,
                                static_cast<double>(quadro.altura) / 2.8);
  constexpr double volta = 6.283185307179586;
  const std::string sombras = ".:-=+*#%@";
  for (std::size_t indice_do_anel = 0; indice_do_anel < 48; ++indice_do_anel)
    for (std::size_t indice_do_tubo = 0; indice_do_tubo < 16; ++indice_do_tubo) {
      const double angulo_do_anel = volta * static_cast<double>(indice_do_anel) / 48.0;
      const double angulo_do_tubo = volta * static_cast<double>(indice_do_tubo) / 16.0;
      const double raio = 1.0 + 0.38 * std::cos(angulo_do_tubo);
      const double horizontal = raio * std::cos(angulo_do_anel);
      const double vertical = raio * std::sin(angulo_do_anel);
      const double fundo = 0.38 * std::sin(angulo_do_tubo);
      const double horizontal_girado = horizontal * std::cos(giro) - fundo * std::sin(giro);
      const double profundidade = horizontal * std::sin(giro) + fundo * std::cos(giro);
      const double vertical_girado = vertical * std::cos(giro * 0.7) - profundidade * std::sin(giro * 0.7);
      const double perspectiva = 3.5 / (3.5 - profundidade);
      const int coluna = static_cast<int>(static_cast<double>(quadro.largura) * 0.5 + horizontal_girado * escala * perspectiva);
      const int linha = static_cast<int>(static_cast<double>(quadro.altura) * 0.45 + vertical_girado * escala * 0.5 * perspectiva);
      if (coluna < 0 || linha < 0 || coluna >= static_cast<int>(quadro.largura) || linha >= static_cast<int>(quadro.altura)) continue;
      const auto indice_da_cella = static_cast<std::size_t>(linha) * quadro.largura + static_cast<std::size_t>(coluna);
      if (profundidades[indice_da_cella] >= profundidade) continue;
      profundidades[indice_da_cella] = profundidade;
      auto& cella = quadro.celulas[indice_da_cella];
      const auto intensidade = static_cast<std::size_t>(std::clamp((profundidade + 1.5) / 3.0, 0.0, 1.0) * 8.0);
      cella.glifo = sombras[intensidade];
      cella.tinta = tokens::rgb(profundidade > 0.25 ? tokens::data3 : tokens::v200);
      cella.pinta = true;
    }
  const std::string legenda = "PREPARANDO CAPA";
  if (quadro.largura >= legenda.size() + 2 && quadro.altura >= 5) {
    const auto inicio = (quadro.largura - legenda.size()) / 2;
    for (std::size_t indice_da_letra = 0; indice_da_letra < legenda.size(); ++indice_da_letra) {
      auto& cella = quadro.celulas[(quadro.altura - 1) * quadro.largura + inicio + indice_da_letra];
      cella = {std::string(1, legenda[indice_da_letra]), tokens::rgb(tokens::data5), true};
    }
  }
  return quadro;
}

ftxui::Element elemento_do_carregamento(std::size_t largura, std::size_t altura, std::size_t passo) {
  if (largura == 0 || altura == 0) return ftxui::emptyElement();
  return elemento_do_espectro(quadro_do_carregamento(largura, altura, passo)) |
      ftxui::size(ftxui::WIDTH, ftxui::EQUAL, static_cast<int>(largura)) |
      ftxui::size(ftxui::HEIGHT, ftxui::EQUAL, static_cast<int>(altura));
}
}
