#include "tui/apresentacao_das_imagens.hpp"
#include <utility>
namespace mysong::tui {
std::size_t ApresentacaoDasImagens::deseja(std::size_t largura, std::size_t altura,
                                         std::string assinatura) {
  if (geracao_ == 0 || largura_ != largura || altura_ != altura || assinatura_ != assinatura) {
    ++geracao_;
    largura_ = largura;
    altura_ = altura;
    assinatura_ = std::move(assinatura);
    preparada_ = desenhada_ = publicada_ = false;
  }
  return geracao_;
}
void ApresentacaoDasImagens::confirma_preparo(std::size_t geracao, bool pronta) {
  if (geracao != geracao_ || publicada_) return;
  preparada_ = pronta;
  if (!pronta) desenhada_ = false;
}
void ApresentacaoDasImagens::confirma_desenho(std::size_t geracao) {
  if (geracao == geracao_ && preparada_) desenhada_ = true;
}
void ApresentacaoDasImagens::invalida() {
  ++geracao_;
  assinatura_.clear();
  preparada_ = desenhada_ = publicada_ = false;
}
bool ApresentacaoDasImagens::precisa_apresentar(std::size_t geracao) const {
  return geracao == geracao_ && preparada_ && !publicada_ && largura_ > 0 && altura_ > 0;
}
bool ApresentacaoDasImagens::pode_publicar(std::size_t geracao, std::size_t largura,
    std::size_t altura, bool redimensionando, bool visivel) const {
  return precisa_apresentar(geracao) && desenhada_ &&
      largura == largura_ && altura == altura_ && !redimensionando && visivel;
}
void ApresentacaoDasImagens::confirma_envio(std::size_t geracao, bool completo) {
  if (geracao == geracao_ && preparada_ && desenhada_ && completo) publicada_ = true;
}
}
