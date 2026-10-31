// ══════════════════════════════════════════════════════════════════════════
//   TRACTADO DA SALA, src/tui/sala.cpp
// ══════════════════════════════════════════════════════════════════════════
// A lavra das peças que o sala.hpp declara. Compõe, e sahe.
//
// DOMÍNIO ......... os retractos e a geometria.
// CONTRA-DOMÍNIO .. cadeias e elementos do FTXUI.
// INVARIANTE ...... funcção alguma d'aqui lê o mundo: nem banco, nem relogio.
// Q.E.D. .......... a bateria arma os retractos á mão e afere-a em papel.
// ══════════════════════════════════════════════════════════════════════════
#include <algorithm>
#include <filesystem>
#include <string_view>
#include <utility>
#include <vector>

#include <ftxui/screen/string.hpp>

#include "tui/arrowline.hpp"
#include "tui/sala.hpp"
#include "tui/tabella.hpp"
#include "tui/tokens.hpp"

namespace mysong::tui {
namespace {
// kMarcadorLinhas, a área do marcador. Seis, e não o tecto: a capa de 16 por
// 9 sahe em cerca d'onze linhas n'um painel de 39, e moldura vazia de vinte
// diria «não ha capa» mais alto do que o painel diz a musica.
constexpr std::size_t kMarcadorLinhas = 6;

// pinta, o texto na tinta do token. Côr crua não entra n'esta obra.
ftxui::Element pinta(const std::string& texto, std::string_view token) {
  const tokens::Triade c = tokens::rgb(token);
  return ftxui::text(texto) | ftxui::color(ftxui::Color::RGB(c.r, c.g, c.b));
}

// substantivo_da, o que se conta, em caixa alta. Singular SEM o `s`.
const char* substantivo_da(Especie especie, bool um) {
  switch (especie) {
    case Especie::Artistas: return um ? "ARTISTA" : "ARTISTAS";
    case Especie::Albuns: return um ? "ÁLBUM" : "ÁLBUNS";
    case Especie::Listas: return um ? "LISTA" : "LISTAS";
    case Especie::Achados: return um ? "ACHADO" : "ACHADOS";
    case Especie::Faixas: break;
  }
  return um ? "FAIXA" : "FAIXAS";
}

// Os numeros da sala nova (issue #102). O LIMIAR do painel é de CEM collunhas
// de TELA, e não de largura util: a tela nova não leva orla, e cem é o numero
// que a issue diz. Metade de cem é cincoenta, e o painel de trinta com a pauta
// de quarenta cabem n'ellas com folga.
constexpr std::size_t kLimiarDoPainel = 100, kPainelMinimo = 30;
constexpr std::size_t kPautaMinima = 40;
// O espectro não desce de seis linhas, e a capa cede-lhe o logar antes d'elle
// encolher: espectro de tres linhas não é serie de dados, é enfeite.
constexpr std::size_t kEspectroMinimo = 6, kCapaPorCento = 45;
// O BLOCO DA LETRA (issue #157, apertado pela #161), quieto debaixo da capa:
// DUAS fileiras do verso corrente (que é o corpo grande da chapa que a lousa
// desenha por cima) e uma do seguinte, logo por baixo d'elle. Tres ao todo, e
// são fixas: bloco que crescesse com o painel faria o verso saltar de logar a
// cada redimensionamento, e o que se pede é justamente que elle fique QUIETO.
constexpr std::size_t kLetraLinhas = 3;
// A chapa cede o logar á pauta quando ella ficaria com menos de tres linhas: a
// pauta é onde se navega, e a chapa diz sómente onde se está.
constexpr std::size_t kPautaLinhasMinimas = 3;

// reparte_o_corpo, as duas metades, dado o alto e a altura que sobraram. Sahe
// á parte da conta do alto por ser a lavra que a tela ESTREITA muda: abaixo do
// limiar não ha painel algum, e a pauta toma a tela toda, como hoje.
void reparte_o_corpo(Sala& sala, std::size_t largura, std::size_t alto,
                     std::size_t corpo) {
  if (corpo == 0) return;
  std::size_t do_painel = 0;
  std::size_t da_pauta = 0;
  
  if (largura >= kLimiarDoPainel && corpo >= kEspectroMinimo + 1) {
    // Tela larga: divide ao meio.
    do_painel = largura / 2;
    if (do_painel < kPainelMinimo || largura - do_painel - 1 < kPautaMinima) {
      // Se a matemática quebrar os mínimos, prioriza a arte.
      da_pauta = 0;
      do_painel = largura;
    } else {
      da_pauta = largura - do_painel - 1;
    }
  } else {
    // Tela estreita: mostra SÓ A ARTE.
    da_pauta = 0;
    do_painel = largura;
  }

  const bool ha_chapa = corpo >= kPautaLinhasMinimas + 1;
  if (ha_chapa && da_pauta > 0) sala.chapa = {0, alto, da_pauta, 1};
  if (da_pauta > 0) sala.pauta = {0, ha_chapa ? alto + 1 : alto, da_pauta, ha_chapa ? corpo - 1 : corpo};

  if (do_painel == 0) return;
  if (da_pauta > 0) sala.divisor = {da_pauta, alto, 1, corpo};
  
  const std::size_t painel_x = da_pauta > 0 ? da_pauta + 1 : 0;
  sala.painel = {painel_x, alto, do_painel, corpo};
  // A FICHA (issue #134) toma a primeira fileira do painel: o titulo e o
  // artista do que sôa, que deixaram a fita. A arte e o espectro repartem o
  // que sobra, pela mesma conta de antes sobre uma fileira a menos.
  sala.ficha = {sala.painel.x, alto, do_painel, 1};
  const std::size_t resto = corpo - 1;
  // O TECTO da capa: quarenta e cinco por cento do painel, e nunca tanto que
  // deixe o espectro abaixo do minimo d'elle. (Evita underflow se resto < minimo)
  const std::size_t espaço_espectro = resto >= kEspectroMinimo ? resto - kEspectroMinimo : 0;
  const std::size_t tecto = std::min(resto * kCapaPorCento / 100, espaço_espectro);
  sala.capa = {sala.painel.x, alto + 1, do_painel, tecto};
  const std::size_t abaixo_da_capa = resto - tecto;
  // A LETRA (issue #157) entra INTEIRA ou não entra: bloco cortado ao meio
  // mostraria meio verso, e meio verso não se lê. Não cabendo com o espectro
  // minimo por baixo, cede tudo, e o espectro toma o que a capa deixou.
  const std::size_t da_letra =
      abaixo_da_capa >= kLetraLinhas + kEspectroMinimo ? kLetraLinhas : 0;
  if (da_letra != 0)
    sala.letra = {sala.painel.x, alto + 1 + tecto, do_painel, da_letra};
  sala.espectro = {sala.painel.x, alto + 1 + tecto + da_letra, do_painel,
                   abaixo_da_capa - da_letra};
}

}  // namespace

std::string texto_da_duracao(int segundos) {
  if (segundos <= 0) return {};
  if (segundos < 60) return std::to_string(segundos) + "s";
  const int minutos = segundos / 60;
  if (minutos < 60) return std::to_string(minutos) + "min";
  // Zero á esquerda nos minutos: «1h5» lê-se hora e cinco HORAS.
  const int resto = minutos % 60;
  return std::to_string(minutos / 60) + "h" + (resto < 10 ? "0" : "") +
         std::to_string(resto);
}

std::string texto_da_conta(std::size_t quantas, Especie especie, int duracao) {
  std::string feita =
      std::to_string(quantas) + " " + substantivo_da(especie, quantas == 1);
  const std::string tempo = texto_da_duracao(duracao);
  if (!tempo.empty()) feita += ", " + tempo;
  return feita;
}

Especie especie_da_secao(Secao secao) {
  switch (secao) {
    case Secao::Artistas: return Especie::Artistas;
    case Secao::Albuns: return Especie::Albuns;
    case Secao::Rois: return Especie::Listas;
    case Secao::Rede: return Especie::Achados;
    case Secao::Favoritas:
    case Secao::Faixas:
    case Secao::Busca:
    case Secao::NoRol:
    case Secao::Lista: break;
  }
  return Especie::Faixas;
}

std::string onde_da_chapa(Secao secao, const std::vector<std::string>& trilha,
                          const std::string& nome_do_catalogo) {
  // A palavra da ABA primeiro, e os degraus de dentro depois: a chapa diz o
  // CAMINHO, e não sómente o ultimo degrau, que era o que o cabeçalho velho
  // dizia. Quem entrou n'um album por um artista lê os dous, e sabe voltar.
  //
  // Degrau de nome VAZIO conta por fóra: o mp3 sem etiqueta de album entra
  // n'um album que se chama nada, e a chapa sahiria com um «▸» sem palavra.
  std::string dito;
  switch (secao) {
    case Secao::Artistas:
    case Secao::Albuns:
    case Secao::Faixas:
    case Secao::Busca: dito = "MY SONG"; break;
    case Secao::Rois:
    case Secao::NoRol: dito = "PLAYLISTS"; break;
    case Secao::Favoritas: dito = "⚡ IN LONE WITH"; break;
    case Secao::Rede: dito = "DOWNLOAD"; break;
    case Secao::Lista:
      dito = "DOWNLOAD \u25b8 SPOTIFY";
      if (!nome_do_catalogo.empty()) dito += " \u25b8 " + nome_do_catalogo;
      return dito;
  }
  for (const std::string& degrau : trilha)
    if (!degrau.empty()) dito += " \u25b8 " + degrau;
  return dito;
}

Sala sala_da_tela(std::size_t largura, std::size_t altura, bool campo_aberto) {
  Sala sala;
  if (largura == 0 || altura == 0) return sala;
  // A ESCADA DO PÉ (issue #125, aparada pela #129 e pela #134), do mais
  // dispensavel ao mais essencial: cede primeiro o rodapé, depois o campo. Os
  // dous cedem ANTES do corpo: tocador sem lista alguma é dar o caminho e
  // fechar a porta. O TRILHO já não existe (issue #134): a onda da faixa, no
  // meio da fita, é o progresso e é o clique que busca, e a linha que elle
  // tomava tornou ao corpo.
  //
  // A FITA É RASA, de UMA fileira. Teve duas por uma leva, e o operador quis
  // de volta a rasa: a fileira de baixo ficava vazia debaixo do rotulo, e o
  // que elle queria era o CENTRO, que fica (o grupo das abas no meio da
  // largura, e o texto centrado em cada segmento). Da altura sahe tambem a
  // chapa em XIROD, que por isso torna a uma fileira sem se lhe tocar.
  // O rodapé de dicas morreu: a barra conserva os controles, e a linha
  // `? ... F10 ...` não deve mais consumir altura da lista.
  std::size_t campo = campo_aberto ? 1u : 0u, fita = 1, rodape = 0;
  const auto pe = [&] { return campo + fita + rodape; };
  if (altura < pe() + 1) rodape = 0;
  // O CAMPO fecha a escada: cede quando, ficando, deixaria o corpo sem fileira
  // alguma. Duas linhas com o campo aberto pediam as duas para o pé, e a lista
  // sommia, contra a promessa do aceite.
  if (altura < pe() + 1) campo = 0;
  std::size_t y = altura;  // a primeira linha ainda por repartir, contada do pé
  if (rodape != 0) sala.rodape = {0, --y, largura, 1};
  y -= fita;
  sala.cabecalho = {0, y, largura, fita};
  if (campo != 0) sala.campo = {0, --y, largura, 1};
  reparte_o_corpo(sala, largura, 0, y);
  return sala;
}

Rectangulo espectro_abaixo_da(const Sala& sala, std::size_t linhas_da_capa) {
  if (sala.painel.vazio()) return {};
  const std::size_t tomadas = std::min(linhas_da_capa, sala.capa.altura);
  // Do pé da arte ao pé do painel: a fileira da ficha fica de fóra por conta
  // propria, que ella mora ACIMA da capa e não abaixo.
  const std::size_t fim = sala.painel.y + sala.painel.altura;
  // O bloco da LETRA (issue #157) fica entre a arte e o espectro: o que a capa
  // não gastou desce para elle, e o espectro principia debaixo d'elle.
  const std::size_t y = sala.capa.y + tomadas + sala.letra.altura;
  return {sala.painel.x, y, sala.painel.largura, fim > y ? fim - y : 0};
}

Ficha ficha_da_faixa(const std::string& caminho, const std::string& titulo,
                     const std::string& artista, const std::string& album) {
  if (caminho.empty()) return {};
  Ficha ficha{titulo, artista, album};
  if (ficha.titulo.empty())
    ficha.titulo = std::filesystem::path(caminho).stem().string();
  return ficha;
}

std::size_t linhas_da_arte(const nucleo::CapaPintada& capa, std::size_t tecto) {
  const std::size_t quer = capa.achada ? capa.linhas.size() : kMarcadorLinhas;
  return std::min(quer, tecto);
}

ftxui::Element elemento_da_arte(const nucleo::CapaPintada& capa,
                                std::size_t largura, std::size_t linhas) {
  // `emptyElement`, e NÃO `text("")`: o `text` do FTXUI pede sempre UMA linha,
  // ainda que nada escreva. Devolvendo-o, o painel sem capa pedia uma linha a
  // mais que a conta lhe deu, e o cinge da faixa do corpo aparava a ultima do
  // espectro em silencio. Medido n'um pty de vinte linhas.
  if (largura == 0 || linhas == 0) return ftxui::emptyElement();
  // O tecto vale tambem para a capa ACHADA. O `elemento_da_capa` pinta TODAS as
  // linhas que traz, e não olha o `linhas` que se lhe passa; a promessa do
  // `linhas_da_arte` é o minimo entre o que veio e o tecto. Sem este cinge,
  // capa mais alta que o tecto empurraria a ficha para fóra do painel.
  if (capa.achada)
    return elemento_da_capa(capa, largura, linhas) |
           ftxui::size(ftxui::HEIGHT, ftxui::LESS_THAN,
                       static_cast<int>(linhas));
  if (largura <= 2 || linhas <= 2) return ftxui::emptyElement();
  return elemento_da_capa(capa, largura - 2, linhas - 2);
}

std::string texto_da_chapa(const Chapa& chapa) {
  std::string dito = chapa.onde;
  if (!dito.empty()) dito += ", ";
  dito += texto_da_conta(chapa.quantas, chapa.especie, chapa.duracao);
  // A VISTA sómente onde ella se cycla: chapa que dissesse «FAIXAS» n'uma
  // lista de listas prometteria uma tecla que alli não faz cousa alguma.
  if (!chapa.vista.empty()) dito += ", " + chapa.vista;
  return dito;
}

// esquerda_da_chapa, o que se pinta á ESQUERDA: o texto, e as encommendas
// logo depois d'elle quando as ha. Serve á pintura e á conta do espaço, para
// que as duas leiam a MESMA cadeia e não divirjam de uma collunha.
static std::string esquerda_da_chapa(const Chapa& chapa) {
  std::string dita = " " + texto_da_chapa(chapa);
  if (!chapa.conselho.empty()) dita += "  " + chapa.conselho;
  if (!chapa.encommendas.empty()) dita += "  " + chapa.encommendas;
  return dita;
}

std::size_t espaco_do_recado(const Chapa& chapa, std::size_t largura) {
  const std::size_t gasto =
      static_cast<std::size_t>(ftxui::string_width(esquerda_da_chapa(chapa)));
  // Duas collunhas de folga: uma de vão entre o texto e o recado, e a do
  // espaço que o recado leva no fim para não encostar na borda.
  return largura > gasto + 2 ? largura - gasto - 2 : 0;
}

ftxui::Element elemento_da_chapa(const Chapa& chapa, std::size_t largura) {
  if (largura == 0) return ftxui::emptyElement();
  const tokens::Triade fundo = tokens::rgb(tokens::panel_hi);
  if (chapa.contador_de_sons) {
    const tokens::Triade fundo_laranja = tokens::rgb(tokens::launcher_glow);
    const std::string texto = " PLANO ARTISTICO ";
    ftxui::Element barra = pinta(texto, tokens::vacuo) |
                           ftxui::bold |
                           ftxui::bgcolor(ftxui::Color::RGB(fundo_laranja.r, fundo_laranja.g, fundo_laranja.b));
    ftxui::Element ponta = pinta(std::string(kPontaDextra), tokens::launcher_glow) |
                           ftxui::bgcolor(ftxui::Color::RGB(fundo.r, fundo.g, fundo.b));
    // Precisa ocupar o restante da largura com o fundo escuro normal.
    ftxui::Element vazio = ftxui::text("") | ftxui::size(ftxui::WIDTH, ftxui::GREATER_THAN, 0) | ftxui::bgcolor(ftxui::Color::RGB(fundo.r, fundo.g, fundo.b));
    return ftxui::hbox({std::move(barra), std::move(ponta), std::move(vazio)}) |
           ftxui::size(ftxui::WIDTH, ftxui::EQUAL,
                       static_cast<int>(largura));
  }
  // A chapa lê-se em TRES pesos, e não n'um: ONDE se está carrega, a conta
  // apaga-se, e a VISTA sahe em chip, que é o que d'ella se cycla. Os bytes são
  // os do `texto_da_chapa`, cella por cella: quem conta o espaço do recado lê
  // aquelle, e um espaço a mais aqui poria o recado uma collunha adiante.
  const std::string vista = chapa.vista.empty() ? "" : " " + chapa.vista;
  std::vector<ftxui::Element> partes = {
      pinta(" " + chapa.onde + (chapa.onde.empty() ? "" : ","),
            tokens::text_heading) |
      ftxui::bold,
      pinta((chapa.onde.empty() ? "" : " ") +
                texto_da_conta(chapa.quantas, chapa.especie, chapa.duracao) +
                (vista.empty() ? "" : ","),
            tokens::text_muted)};
  if (!vista.empty()) {
    const tokens::Triade chip = tokens::rgb(tokens::raised);
    partes.push_back(pinta(vista, tokens::text_primary) |
                     ftxui::bgcolor(ftxui::Color::RGB(chip.r, chip.g, chip.b)));
  }
  // O CONSELHO em glow_soft, logo depois da conta: a pauta vazia é o unico
  // estado em que a chapa tem de CHAMAR o dedo, e o glow é d'esta Casa o que
  // chama. Vae antes das encommendas, que ellas correm com a lista cheia.
  if (!chapa.conselho.empty())
    partes.push_back(pinta("  " + chapa.conselho, tokens::glow_soft));
  // As ENCOMMENDAS em data2, que é o amarello do Poente Contido: ellas são
  // ESTADO em curso, e estado é acento. Vão logo á direita do texto, e nunca
  // no fim: alli o primeiro aviso comprido comia-lhes o logar.
  if (!chapa.encommendas.empty())
    partes.push_back(pinta("  " + chapa.encommendas, tokens::data2));
  const std::size_t sobra = espaco_do_recado(chapa, largura);
  if (!chapa.recado.empty() && sobra > 0) {
    partes.push_back(ftxui::filler());
    partes.push_back(pinta(chapa.recado + " ", tokens::glow_soft) |
                     ftxui::size(ftxui::WIDTH, ftxui::LESS_THAN,
                                 static_cast<int>(sobra + 1)));
  }
  return ftxui::hbox(std::move(partes)) |
         ftxui::bgcolor(ftxui::Color::RGB(fundo.r, fundo.g, fundo.b)) |
         ftxui::size(ftxui::WIDTH, ftxui::EQUAL, static_cast<int>(largura));
}

ftxui::Element elemento_do_divisor(std::size_t altura) {
  if (altura == 0) return ftxui::emptyElement();
  // O traço PESADO vertical, e não o `separator` de fabrica: aquelle pinta na
  // côr herdada, e esta Casa não deixa côr por decretar.
  std::vector<ftxui::Element> cellas;
  cellas.reserve(altura);
  for (std::size_t l = 0; l < altura; ++l)
    cellas.push_back(pinta("\u2503", tokens::line_dim));
  return ftxui::vbox(std::move(cellas));
}

ftxui::Element elemento_do_painel(ftxui::Element arte, ftxui::Element baixo,
                                  std::size_t largura) {
  if (largura == 0) return ftxui::emptyElement();
  // O fundo `panel` veste a collunna inteira, e é elle que a aparta da pauta
  // por dentro; por fóra aparta-a o divisor, que é collunha propria.
  const tokens::Triade fundo = tokens::rgb(tokens::panel);
  // A ARTE vae CENTRADA, que é o que a issue pede. O chafa guarda a proporção,
  // d'onde a capa quadrada n'um painel largo sahe mais estreita que elle: sem
  // o centro ella ficava encostada á esquerda, com o vão todo de um lado só.
  // O `hcenter` mede o que a arte pediu, e não o que o painel tem, donde a
  // capa que enche a largura não se desloca de uma collunha.
  return ftxui::vbox({std::move(arte) | ftxui::hcenter, std::move(baixo)}) |
         ftxui::bgcolor(ftxui::Color::RGB(fundo.r, fundo.g, fundo.b)) |
         ftxui::size(ftxui::WIDTH, ftxui::EQUAL, static_cast<int>(largura));
}


namespace {

// aparada, o texto cortado a `largura` collunhas do terminal, com «…» a
// fechar. Conta collunhas pelo `string_width`, e não pontos de codigo: ha
// titulo com kanji e com emoji, que valem duas.
std::string aparada(const std::string& texto, std::size_t largura) {
  if (largura == 0) return {};
  if (static_cast<std::size_t>(ftxui::string_width(texto)) <= largura)
    return texto;
  std::string feito;
  std::size_t gastas = 0;
  for (std::size_t i = 0; i < texto.size();) {
    std::size_t fim = i + 1;
    while (fim < texto.size() &&
           (static_cast<unsigned char>(texto[fim]) & 0xC0) == 0x80)
      ++fim;
    const std::string letra = texto.substr(i, fim - i);
    const std::size_t vale =
        static_cast<std::size_t>(ftxui::string_width(letra));
    if (gastas + vale > largura - 1) break;
    feito += letra;
    gastas += vale;
    i = fim;
  }
  return feito + "\u2026";
}

// O que aparta o titulo do artista: dous espaços, o ponto do meio, dous
// espaços. Cinco collunhas, e a conta de baixo sabe-o por este nome.
constexpr std::string_view kEntreTituloEArtista = "  \u00b7  ";
constexpr std::size_t kCollunhasDoEntre = 5;

}  // namespace

ftxui::Element elemento_da_ficha(const Ficha& ficha, std::size_t largura) {
  if (largura == 0) return ftxui::emptyElement();
  const auto collunhas = [](const std::string& s) {
    return static_cast<std::size_t>(ftxui::string_width(s));
  };
  const bool ha = !ficha.titulo.empty();
  std::string titulo = ha ? ficha.titulo : "(nada toca)";
  std::string artista = ha ? ficha.artista : std::string();
  // O ARTISTA cede primeiro: cortado ao que sobra, e inteiro quando nem tres
  // collunhas lhe sobram. O titulo é o que se veio ver, e corta por ultimo.
  if (!artista.empty() &&
      collunhas(titulo) + kCollunhasDoEntre + collunhas(artista) > largura) {
    const std::size_t sobra =
        largura > collunhas(titulo) + kCollunhasDoEntre
            ? largura - collunhas(titulo) - kCollunhasDoEntre
            : 0;
    if (sobra >= 3) artista = aparada(artista, sobra);
    else artista.clear();
  }
  if (collunhas(titulo) > largura) titulo = aparada(titulo, largura);
  const std::size_t usado =
      collunhas(titulo) +
      (artista.empty() ? 0 : kCollunhasDoEntre + collunhas(artista));
  const std::size_t antes = usado < largura ? (largura - usado) / 2 : 0;
  const std::size_t depois = usado + antes < largura ? largura - usado - antes : 0;
  std::vector<ftxui::Element> partes;
  partes.push_back(ftxui::text(std::string(antes, ' ')));
  partes.push_back(
      pinta(titulo, ha ? tokens::text_bright : tokens::text_muted) | ftxui::bold);
  if (!artista.empty())
    partes.push_back(
        pinta(std::string(kEntreTituloEArtista) + artista, tokens::text_muted));
  partes.push_back(ftxui::text(std::string(depois, ' ')));
  const tokens::Triade fundo = tokens::rgb(tokens::panel);
  return ftxui::hbox(std::move(partes)) |
         ftxui::bgcolor(ftxui::Color::RGB(fundo.r, fundo.g, fundo.b)) |
         ftxui::size(ftxui::WIDTH, ftxui::EQUAL, static_cast<int>(largura)) |
         ftxui::size(ftxui::HEIGHT, ftxui::EQUAL, 1);
}

}  // namespace mysong::tui

//   Da lavra do eminente Doutor BURAGA KYO., buraga-kyo ✒
// ══════════════════════════════════════════════════════════════════════════

namespace mysong::tui {

ftxui::Element elemento_das_colunas(const Sala& sala, ftxui::Element esquerda,
                                   ftxui::Element direita, std::size_t altura) {
  using namespace ftxui;
  const auto limita = [altura](Element conteudo, std::size_t largura) {
    return std::move(conteudo) | size(WIDTH, EQUAL, static_cast<int>(largura)) |
        size(HEIGHT, EQUAL, static_cast<int>(altura));
  };
  Elements colunas;
  if (!sala.pauta.vazio() || !sala.chapa.vazio())
    colunas.push_back(limita(std::move(esquerda),
                            std::max(sala.pauta.largura, sala.chapa.largura)));
  if (!sala.painel.vazio()) {
    if (!colunas.empty())
      colunas.push_back(elemento_do_divisor(altura) |
          size(WIDTH, EQUAL, static_cast<int>(sala.divisor.largura)));
    colunas.push_back(limita(std::move(direita), sala.painel.largura));
  }
  return hbox(std::move(colunas)) | size(HEIGHT, EQUAL, static_cast<int>(altura));
}

}  // namespace mysong::tui
