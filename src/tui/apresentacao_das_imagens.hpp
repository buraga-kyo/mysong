#pragma once
#include <cstddef>
#include <string>

namespace mysong::tui {
// O PREPARO não é a ENTREGA. Uma medida nova invalida as confirmações da
// antiga; resultado de um trabalho atrasado não pode libertar a nova imagem.
// O desenho confirma-se na tarefa seguinte do FTXUI, depois de o quadro que
// continha a capa pronta ter sido enviado ao terminal. Só então vem a lousa.
class ApresentacaoDasImagens {
 public:
  std::size_t deseja(std::size_t largura, std::size_t altura, std::string assinatura);
  void confirma_preparo(std::size_t geracao, bool pronta);
  void confirma_desenho(std::size_t geracao);
  void invalida();
  bool precisa_apresentar(std::size_t geracao) const;
  bool pode_publicar(std::size_t geracao, std::size_t largura,
                    std::size_t altura, bool redimensionando, bool visivel) const;
  void confirma_envio(std::size_t geracao, bool completo);
 private:
  std::size_t geracao_ = 0, largura_ = 0, altura_ = 0;
  std::string assinatura_;
  bool preparada_ = false, desenhada_ = false, publicada_ = false;
};
}
