#include "tui/catalogo_de_comandos.hpp"
namespace mysong::tui {
namespace {
std::vector<GrupoDaAjuda> grupos_do_catalogo() {
  return {
      {"TOCADOR",
       {{"espaço  F7", "pausa tocando, retoma pausado"},
        {"n  F8", "faixa seguinte"},
        {"p  F6", "faixa anterior"},
        {"u", "põe a faixa local eleita em tocar a seguir"},
        {"U", "mostra prioridades: Delete retira; C limpa pendentes"},
        {".", "busca 5 s para a frente"},
        {",", "busca 5 s para trás"},
        {"+", "aumenta volume em cinco"},
        {"-", "diminui volume em cinco"},
        {"F11  F10", "volume, por degrau de cinco"},
        {"F9", "cala o som e devolve o que havia"},
        {"z", "liga e desliga o embaralhar"},
        {"x", "repetir: nenhuma, uma, todas"},
        {"l", "esconde e mostra a letra"},
        {"v", "abre a faixa em janela de vídeo"},
        {"F4", "escolhe visualização do espectro"},
        {"F5", "abre o equalizador de dez bandas"},
        {"F12", "abre as músicas favoritas"},
        {"*", "marca ou desmarca a faixa eleita como favorita"},
        {"Ctrl+K", "pesquisa e executa comandos pelo nome"}}},
      {"NAVEGAÇÃO",
       {{"↑  ↓  ←  →", "anda pelo layout, de peça em peça"},
        {"Enter", "entra na secção ou toca a faixa eleita"},
        {"Esc  Backspace", "volta um degrau"},
        {"1", "abre a aba MY SONG"},
        {"2", "abre a aba PLAYLISTS"},
        {"3", "abre a aba DOWNLOAD"},
        {"4", "abre ⚡ IN LONE WITH, suas favoritas"},
        {"Tab", "vai á próxima aba"},
        {"Shift+Tab", "volta á aba anterior"},
        {"o", "vista: faixas, artistas, álbuns"},
        {"j", "desce na lista"},
        {"k", "sobe na lista"},
        {"g  Home", "vai ao princípio da lista"},
        {"G  End", "vai ao fim da lista"},
        {"/", "filtra a lista à vista"},
        {"r", "varre o acervo outra vez"},
        {"?  F1", "abre e fecha este HELP"},
        {"e", "estatísticas de músicas e artistas ouvidos"},
        {"i", "separar voz e instrumentos, ajustar a mistura"},
        {"[", "adianta a letra em 0,5s; salva por música"},
        {"]", "atrasa a letra em 0,5s; salva por música"},
        {"\\", "zera o ajuste de tempo da letra"},
        {"q", "sai"}}},
      {"FAIXA",
       {{"B", "edita a pasta da biblioteca; reinicie após salvar"},
       {"F2", "renomeia a faixa eleita e o arquivo"},
        {"Delete", "manda a faixa à lixeira (pergunta)"},
        {"m", "abre o menu de contexto da faixa"},
        {"a", "junta a faixa eleita à lista alvo"},
        {"s  S", "responde sim à pergunta do apagar"}}},
      {"PLAYLISTS",
       {{"P", "as listas"},
        {"c", "cria lista (pede o nome)"},
        {"R", "renomeia a lista"},
        {"D", "apaga a lista (pergunta)"},
        {"t", "retira o item eleito da lista"},
        {"K", "move o item para cima"},
        {"J", "move o item para baixo"}}},
      {"DOWNLOAD",
       {{"s", "busca na rede; Enter baixa o achado"},
        {"f", "fonte: YouTube, YT Music, Spotify"},
        {"A", "trava ou destrava as animações"},
        {"b", "baixa faixa ou playlist por URL"},
        {"I", "lê uma playlist pública do Spotify"},
        {"T", "baixa todas as faixas da lista lida"},
        {"P", "para o download mostrado no painel"},
        {"R", "recomeça download parado ou com erro"},
        {"C", "limpa downloads concluídos, parados e falhos"},
        {"V", "vê o próximo download"}}},
      {"RATO",
       {{"clique", "aba, faixa, botões: o que dizem"},
        {"clique", "na onda busca; na capa pausa"},
        {"direito", "menu de contexto da faixa"},
        {"roda", "anda três linhas na pauta"},
        {"roda na letra", "rola o texto quando não há sincronização"},
        {"arrastar", "pega a faixa e larga onde ela vai"}}},
  };
}

std::optional<ftxui::Event> tecla_do_comando(const std::string& atalho) {
  using ftxui::Event;
  if (atalho == "Ctrl+K") return Event::CtrlK;
  if (atalho == "espaço  F7") return Event::Character(' ');
  if (atalho == "n  F8") return Event::Character('n');
  if (atalho == "p  F6") return Event::Character('p');
  if (atalho == "?  F1") return Event::F1;
  if (atalho == "F2") return Event::F2;
  if (atalho == "F4") return Event::F4;
  if (atalho == "F5") return Event::F5;
  if (atalho == "F9") return Event::F9;
  if (atalho == "F12") return Event::F12;
  if (atalho == "Delete") return Event::Delete;
  if (atalho == "Tab") return Event::Tab;
  if (atalho == "Shift+Tab") return Event::TabReverse;
  if (atalho == "g  Home") return Event::Home;
  if (atalho == "G  End") return Event::End;
  if (atalho == "Enter") return Event::Return;
  if (atalho == "Esc  Backspace") return Event::Escape;
  if (atalho.size() == 1) return Event::Character(atalho);
  return std::nullopt;
}
}
bool comando_disponivel(const ComandoRegistrado& comando, const ContextoDaPaleta& contexto) {
  if (!comando.tecla || comando.grupo == "RATO") return false;
  const auto& tecla = comando.atalho;
  if (tecla == "*" || tecla == "u" || tecla == "v" || tecla == "F2" || tecla == "Delete" || tecla == "a")
    return contexto.faixa_local;
  if (comando.grupo == "PLAYLISTS") {
    if (tecla == "P") return !contexto.download;
    if (tecla == "R" || tecla == "D" || tecla == "t" || tecla == "K" || tecla == "J")
      return contexto.lista && !contexto.download;
  }
  if (comando.grupo == "DOWNLOAD") {
    if (tecla == "P" || tecla == "R" || tecla == "C" || tecla == "V") return contexto.download;
    if (tecla == "T") return contexto.catalogo;
    if (tecla == "f") return contexto.download;
  }
  return true;
}
const std::vector<ComandoRegistrado>& catalogo_de_comandos() {
  static const auto registro = [] {
    std::vector<ComandoRegistrado> comandos;
    for (const auto& grupo : grupos_do_catalogo())
      for (const auto& item : grupo.linhas)
        comandos.push_back({grupo.nome, item.tecla, item.faz, tecla_do_comando(item.tecla)});
    return comandos;
  }();
  return registro;
}
}
