# Dos modos, da curva do som, das favoritas e da paleta de commandos

Os quatro recursos usam paineis de escolha com a mesma regra: setas elegem,
Enter executa e Esc volta. O campo de busca recebe texto sem disparar atalhos
da tela que ficou por baixo. `/` abre esse campo; Tab alterna entre digitar e
operar os controles do painel. Ctrl+U limpa o filtro e Backspace apaga um
caracter UTF-8 inteiro. A busca ignora caixa e os acentos correntes do português.

| Atalho na tela principal | Recurso |
| --- | --- |
| F4 | Escolher visualização do espectro |
| F5 | Equalizador e suas predefinições |
| * | Marcar ou desmarcar a faixa local eleita como favorita |
| F12 | Colecção de favoritas |
| Ctrl+K | Pesquisar e executar commandos |

## § I. Os quatro modos do espectro

O registro de `tui/visualizacoes` descreve chave, nome e modo. O compositor
recebe bandas, dimensões, mudo e picos já medidos. Não abre captura, processo
ou relogio proprio. O modo clássico continua usando o compositor anterior.

- **Barras clássicas:** as columnas verticaes que já existiam.
- **Espelho central:** as mesmas magnitudes refletidas acima e abaixo do centro.
- **Constelação de pontos:** só o ponto superior de cada columna.
- **Pulso geométrico:** contorno que se expande pela energia média das bandas.

Os dados actuaes são magnitudes mono do analisador. Não se apresentam como
medidores esquerdo/direito, pois esses canais não foram medidos separadamente.
Mudo conserva a tinta de repouso das barras, espelho e pontos; o pulso recolhe-se.
Dimensões vazias e valores não finitos são tratados pelo compositor.

Enter em F4 aplica e guarda o modo. A proxima abertura recupera a escolha; uma
chave desconhecida no banco volta ao modo de barras. Se a gravação falhar, o
modo ainda vale nesta sessão e o painel informa essa differença.

## § II. O equalizador pertence ao audio d'esta Casa

F5 apresenta Plano, Rock, Pop, Jazz, Voz, Reforço de graves, Reforço de agudos
e Acústico. Enter numa curva aplica seus dez ganhos. Abaixo d'ellas estão as
bandas: 70, 180, 320, 600, 1000, 3000, 6000, 12000, 14000 e 16000 Hz.

Escolha uma banda e use esquerda/direita ou menos/mais para alterar um dB por
vez, entre -12 e +12 dB. A tecla zero volta ao plano. Se estiver digitando um
filtro, Tab devolve o controle ás bandas; os mesmos sinais então deixam de
ser texto e passam a ajustar o ganho. O painel preserva a banda eleita ao
actualizar seus valores.

O Tocador só publica ganhos depois de o motor os aceitar. A libmpv recebe um
filtro `lavfi` rotulado `mysong-equalizador`: actualizar substitue esse rótulo,
e Plano remove só esse filtro. Não se esvazia a cadeia inteira de filtros e
não se toca no `lavfi-complex` usado pela mistura das partes. A cadeia normal
de audio vem depois do grafo complexo, como descreve o
[manual do mpv](https://mpv.io/manual/stable/#audio-filters).

A curva usa filtros paramétricos, atenuação anterior conforme o maior reforço
e limitador final para conter picos. Isso pode reduzir o volume percebido; o
numero do volume do tocador continua sendo o que o operador escolheu. O volume
do systema não muda. O projecto não recompõe decodificador nem implementa um
segundo processador de audio em C++.

A equalização actua no motor de audio do MySong, incluindo a saída da mistura.
A janella externa de video usa outro processo e não recebe esta curva. Trocar
de faixa conserva o filtro. Se o motor recusar um ajuste, o estado publicado
continua na curva anterior e o painel informa a recusa. Dependendo da libmpv e
dos filtros installados, certas cadeias podem não estar disponíveis.

Ganhos validos são guardados depois da aplicação. Preferencia corrompida é
recusada no arranque; usa-se a curva plana. A sessão de reprodução e o arquivo
de ajustes não são reescriptos para conservar a curva.

## § III. A favorita não pertence ao índice reconstruível

O banco `$XDG_DATA_HOME/mysong/gostos.sqlite3`, ou
`~/.local/share/mysong/gostos.sqlite3`, guarda favoritas e preferencias. As
faixas favoritas têm caminho absoluto, titulo, artista e album. O caminho é
a identidade; marcar em outra vista da mesma faixa não cria outra entrada.

`*` actua sobre a faixa local eleita, sem interromper a reprodução. Em artista,
album, cabeçalho ou resultado de rede pede-se uma faixa local primeiro.
F12 apresenta a colecção, com as marcas mais recentes no alto. O filtro
pesquisa titulo, artista e album.

No painel de favoritas:

- Enter toca a lista filtrada a partir da eleita, substituindo a fila como ao
  iniciar outra lista. Pedidos de prioridade da lista anterior são limpos.
- `u` põe a eleita em tocar a seguir, sem substituir a lista corrente.
- Delete desmarca a eleita. Não apaga arquivo, etiqueta nem playlist salva.

Arquivos ausentes permanecem na colecção com esse aviso, mas não são activados
para tocar. Podem ser desmarcados; não se perde uma favorita só porque o disco
está temporariamente desmontado. Renomear pelo MySong actualiza tambem seu
caminho e metadados no banco. Renomeações feitas por outro programma não são
adivinhadas pelo armazenamento.

Alternar usa uma transacção `BEGIN IMMEDIATE`: duas conexões não podem perder
uma alternância por lerem ambas o mesmo estado. Desmarcar é operação idempotente,
para que uma linha já desmarcada por outro cliente não volte a ser favorita.
Falhas do banco são informadas; o painel não promette uma marca que não gravou.

## § IV. A paleta e a ajuda lêem o mesmo catálogo

`Ctrl+K` abre a busca já recebendo texto. Digite, por exemplo, equalizador,
favoritas, volume, espectro, lista ou letra. As setas elegem o resultado; Enter
fecha a paleta e envia o evento de tecla do commando á MESMA funcção que recebe
o teclado. A janela não ganha um segundo switch para executar esses recursos.

O catálogo descreve grupo, atalho, explicação e evento executável. A ajuda é
derivada d'esse catálogo; as descrições não são mantidas em duas listas. Gestos
do rato e linhas que agrupam operações ambiguas continuam na ajuda, mas não
viram execução inventada na paleta. Volume, busca, abas e movimento na lista
possuem entradas individuaes para poder ser escolhidos pelo nome.

Algumas entradas aparecem apagadas conforme o contexto: uma operação sobre
faixa precisa de faixa local, operações de download precisam d'essa vista,
e baixar um catálogo precisa de catálogo carregado. As guardas originaes do
manipulador continuam valendo. Renomear ou apagar seguem os mesmos prompts e
confirmações já existentes; escolher pela paleta não os contorna.

Resultados de rede e acompanhamento automatico da seleção aguardam enquanto
o painel está aberto. Assim a vista que forneceu o contexto não muda debaixo
do commando eleito. O audio e os serviços continuam pulsando normalmente.

## § V. Provas e limites

A bateria verifica registro dos modos, simetria, pontos por columna, mudo,
valores invalidos, ganhos e recusa do motor, leitura posterior do banco,
renomeação, desmarcação idempotente, alternâncias concorrentes, filtros com
acentos, apagamento UTF-8, eleição estável e contexto dos commandos.

A integração do filtro foi conferida num mpv real com saída `null`: adicionar,
substituir pelo mesmo rótulo e retirar deixam a cadeia esperada, sem tocar som
no systema. Um ensaio em pseudo-terminal, com dados e fonte real isolados em
pasta temporaria, abriu visualizadores e equalizador, gravou Espelho e Rock,
executou Favoritas pela paleta e encerrou com codigo zero.
