#pragma once
#include "aplicacao/correio.hpp"
#include "tui/navegador.hpp"

namespace mysong::tui {
// O transporte é da applicação; conserva-se o nome usado pelos paineis.
// Só a carga Linha pertence á apresentação, e por isso o apelido fica aqui.
template <class Carga>
using CorreioDe = mysong::aplicacao::CorreioDe<Carga>;
using Correio = CorreioDe<Linha>;
}  // namespace mysong::tui
