#pragma once
#include <cstddef>
#include "tui/espectro.hpp"

namespace mysong::tui {
// Um pequeno palco ASCII: chuva de caracteres e um anel tridimensional.
// Inspirado nas formas e rastros do limitn3ss0xf do Braga, refeito em C++.
// O passo vem de quem chama: mesma medida e mesmo passo dão o mesmo quadro,
// sem relogio, sorteio global, processo externo ou escapes de terminal.
Quadro quadro_do_carregamento(std::size_t largura, std::size_t altura,
                              std::size_t passo);
ftxui::Element elemento_do_carregamento(std::size_t largura, std::size_t altura,
                                       std::size_t passo);
}
