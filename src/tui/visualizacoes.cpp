#include "tui/visualizacoes.hpp"
#include <algorithm>
#include <cmath>
namespace mysong::tui {
const std::array<DescricaoVisual, 4>& visualizacoes() {
  static const std::array<DescricaoVisual, 4> registro{{
      {ModoVisual::Barras, "barras", "Barras clássicas"},
      {ModoVisual::Espelho, "espelho", "Espelho central"},
      {ModoVisual::Pontos, "pontos", "Constelação de pontos"},
      {ModoVisual::Pulso, "pulso", "Pulso geométrico"}}};
  return registro;
}
std::optional<ModoVisual> modo_visual_de(std::string_view chave) {
  for (const auto& descricao : visualizacoes()) if (descricao.chave == chave) return descricao.modo;
  return std::nullopt;
}
Quadro compor_visualizacao(ModoVisual modo, const std::vector<float>& bandas,
    std::size_t largura, std::size_t altura, bool mudo,
    const std::vector<float>& centros, const std::vector<float>& picos) {
  auto quadro = compor(bandas, largura, altura, mudo, centros, picos);
  if (modo == ModoVisual::Barras || quadro.celulas.empty()) return quadro;
  if (modo == ModoVisual::Espelho) {
    const auto metade = compor(bandas, quadro.largura, (quadro.altura + 1) / 2, mudo, centros, picos);
    for (std::size_t linha = 0; linha < quadro.altura; ++linha)
      for (std::size_t coluna = 0; coluna < quadro.largura; ++coluna)
        quadro.celulas[linha * quadro.largura + coluna] =
            metade.em(std::min(linha, quadro.altura - 1 - linha), coluna);
  } else if (modo == ModoVisual::Pontos) {
    for (std::size_t coluna = 0; coluna < quadro.largura; ++coluna) {
      bool encontrou_ponto = false;
      for (std::size_t linha = 0; linha < quadro.altura; ++linha) {
        auto& celula = quadro.celulas[linha * quadro.largura + coluna];
        if (!celula.pinta) continue;
        if (encontrou_ponto) celula = Celula{};
        else { celula.glifo = "•"; encontrou_ponto = true; }
      }
    }
  } else {
    std::fill(quadro.celulas.begin(), quadro.celulas.end(), Celula{});
    double energia = 0;
    for (const auto banda : bandas) if (std::isfinite(banda)) energia += std::clamp(banda, 0.0f, 1.0f);
    energia = bandas.empty() || mudo ? 0 : energia / static_cast<double>(bandas.size());
    if (energia <= 0) return quadro;
    const auto margem_horizontal = static_cast<std::size_t>((1 - energia) * (quadro.largura - 1) / 2);
    const auto margem_vertical = static_cast<std::size_t>((1 - energia) * (quadro.altura - 1) / 2);
    for (std::size_t linha = margem_vertical; linha < quadro.altura - margem_vertical; ++linha)
      for (std::size_t coluna = margem_horizontal; coluna < quadro.largura - margem_horizontal; ++coluna)
        if (linha == margem_vertical || linha + 1 == quadro.altura - margem_vertical ||
            coluna == margem_horizontal || coluna + 1 == quadro.largura - margem_horizontal) {
          auto& celula = quadro.celulas[linha * quadro.largura + coluna];
          celula.glifo = "•"; celula.pinta = true; celula.tinta = tokens::rgb(tokens::glow_ice);
        }
  }
  return quadro;
}
}
