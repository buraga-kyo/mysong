# Do tocar a seguir, ou do desvio que não desfaz o percurso

Imagine o album tocando A, B, C, D, E. Em A, o operador pede E e depois C.
O que se ouve é A, E, C, B; depois o album segue C, D, E. As prioridades não
retiram faixas do album: são pedidos explicitos antes da continuação normal.
A ordem original fica intacta. Uma musica pedida pode tornar no percurso normal.

## § I. Os controles do operador

- `u`, sobre uma faixa local, põe a faixa ao fim dos pedidos de prioridade.
- `U` abre o painel **Tocar a seguir**, mostrando os pedidos ainda pendentes.
- Setas para cima e para baixo, ou `k` e `j`, escolhem o pedido no painel.
- `Delete` retira o pedido eleito, sem apagar arquivo nem alterar playlist salva.
- `C` limpa os pendentes, sem interromper a prioridade que já está tocando.
- `U`, `Esc` ou `q` fecham o painel. Aqui `q` volta á tela, não encerra o programma.
- Espaço, próxima, anterior, volume e mudo continuam disponíveis no painel.

Artistas, albuns, resultados de rede e cabeçalhos não são caminhos de faixas
locaes. N'elles `u` pede que se escolha uma faixa local primeiro. Campo de texto
continua sendo campo: digitar u ou U não encommenda musica nem abre painel.

Pedir não começa a tocar nem interrompe som algum. Se não havia fila, o primeiro
caminho é acrescentado á lista e fica pendente; `n` ou `F8` inicia a prioridade.
O mesmo pedido não entra duas vezes nos pendentes. Já a faixa que saiu dos
pendentes e começou a tocar pode ser pedida de novo: repetir deliberadamente
uma canção é escolha legitima.

## § II. A origem do percurso

Na primeira prioridade, a fila guarda o assento da faixa de origem. Os pedidos
seguintes mudam a faixa corrente, mas não essa origem. Esgotados os pedidos,
a fila continua a partir do ponto suspenso.

Com embaralhamento ligado, a continuação usa a MESMA permutação. Não se sorteia
outro percurso porque houve pedido. Se o operador mudar o embaralhamento durante
a prioridade, a origem continua sendo o ponto de retorno; ligar o modo então
cria a nova permutação a partir d'essa origem, sem trocar a musica já tocando.

`Anterior` durante uma prioridade volta á faixa de origem e conserva os pedidos
pendentes. Não tenta adivinhar uma pilha de musicas ouvidas. `Próxima` volta a
consumir o primeiro pendente; sem pendentes, segue o percurso normal.

Eleger uma faixa explicitamente abandona o desvio actual e muda a origem dos
proximos pedidos. Tocar uma lista com conteudo differente limpa as prioridades,
para que assentos da lista antiga não passem a nomear faixas da nova. Seleccionar
outra faixa da MESMA lista conserva os pendentes. Recomeçar a corrente pelo
commando `tocar` conserva a origem quando a corrente é prioridade.

## § III. Repetir não prende o pedido do operador

Pedidos explicitos têm precedencia sobre repetir uma. No fim natural da faixa,
a prioridade pendente começa. No fim da ultima prioridade, repetir uma devolve
a faixa de origem e volta a repeti-la. Avanço manual continua ignorando repetir
uma, como já fazia antes.

Repetir todas conserva o giro do percurso normal. Sem repetição, quando a origem
estava no ultimo assento, não ha continuação depois das prioridades: o som pára
e a ultima prioridade continua sendo a faixa corrente exibida. A fila não mostra
como tocada uma origem que só foi consultada para descobrir a borda.

Pausar, parar ou uma batida de relogio qualquer não consomem prioridades. Só fim
natural ou avanço explicito o fazem. Se o motor recusar uma prioridade, o pedido
já foi consumido e o tocador fica parado, como nas demais falhas de transição;
um novo avanço pode tentar o pendente seguinte ou continuar o album. Não ha laço
de tentativa infinita escondido no relogio.

## § IV. Por que o pedido guarda assento e a tela guarda revisão

A `Fila` guarda assentos da lista, sem copiar caminho em tres logares. Renomear
a faixa altera o caminho da lista e vale tambem para a prioridade. Faixa pedida
de outra vista é acrescentada ao fim da lista, sem reorganizar os assentos que
já existiam. Remover uma prioridade retira só o pedido: a faixa continua na lista.

O `Tocador` fornece `RetractoDasPrioridades`: caminhos pendentes, revisão e a
noticia de haver prioridade em curso. A cópia sahe de uma tomada da tranca.
A tela guarda esse retracto para desenhar e elege por caminho quando chegam
actualizações; não transporta referencia para dentro da fila viva.

Se a primeira prioridade começou a tocar depois do desenho, o segundo pedido
herdou o indice zero. Apagar indice zero sem conferir o tempo seria apagar a
musica errada. Por isso retirar e limpar exigem a revisão que o operador viu.
Se mudou, recusam-se e a tela pede para conferir a lista novamente.

Teclado e socket passam pelas mesmas `AcoesDeReproducao`. `Next` e `Previous`
do MPRIS tambem chegam a essa casa e obedecem á mesma fila. Não se acrescentou
extensão particular de encommenda ao protocolo padrão do MPRIS. Os verbos
novos do socket estão no [seu contracto](protocolo-do-socket.md).

## § V. A prioridade tambem sobrevive á sessão

A [retomada de sessão](retomada-de-sessao.md) guarda lista, prioridade corrente,
pendentes, origem e permutação juntos. Abrir sem argumentos recupera esse estado
pausado. O interruptor `retomar_sessao = nao` impede a leitura e a gravação.

A bateria cobre ordem dos pedidos, volta ao album, embaralhamento, repetição,
anterior, eleição explicita, revisão envelhecida, renomeação, troca de lista,
pausa, fim natural, recusa do motor, protocolo e taboada do painel. Tudo sem
placa de som, rede nem terminal interactivo.


O campo `tocando_prioridade` identifica a origem da faixa corrente; para saber
se o som está tocando, pausado ou parado, leia tambem `estado`. Uma prioridade
parada por fim da lista continua identificada como tal até mudar a eleição.
