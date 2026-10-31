#pragma once
#include "tui/espectro.hpp"
#include <array>
#include <optional>
namespace mysong::tui {
// Um registro fechado de modos sobre as MESMAS bandas. Nenhum modo abre
// captura ou mede canal que o analisador não entregou: são magnitudes mono.
enum class ModoVisual { Barras, Espelho, Pontos, Pulso };
struct DescricaoVisual { ModoVisual modo; std::string_view chave, nome; };
const std::array<DescricaoVisual, 4>& visualizacoes();
std::optional<ModoVisual> modo_visual_de(std::string_view chave);
Quadro compor_visualizacao(ModoVisual modo, const std::vector<float>& bandas,
    std::size_t largura, std::size_t altura, bool mudo = false,
    const std::vector<float>& centros = {}, const std::vector<float>& picos = {});
}
