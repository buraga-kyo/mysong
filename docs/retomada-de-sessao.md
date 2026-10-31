# Da sessão que fica guardada e da musica que espera pelo operador

Fechar o MySong pela sahida normal guarda a reprodução. Abrir novamente sem
faixas na linha de commando recupera a lista e a eleição **pausadas**. Espaço,
F7 ou o commando remoto de retomar carregam a faixa e procuram a posição salva.
Não se começa a tocar só porque o programma foi aberto.

## § I. O que fica no arquivo

A sessão mora em `$XDG_DATA_HOME/mysong/sessao.json`; sem essa variavel, fica
em `~/.local/share/mysong/sessao.json`. É vizinha do índice, não parte d'elle:
reconstruir a bibliotheca não apaga a reprodução guardada.

O arquivo tem versão propria, actualmente um. Guarda:

- Os caminhos da lista na ordem em que estavam.
- O indice da faixa corrente e sua posição em segundos.
- A duração conhecida, usada para apresentar a barra antes de carregar o motor.
- Embaralhamento e repetição.
- A permutação inteira do sorteio, preservando o percurso sem novo sorteio.
- Os pedidos pendentes de tocar a seguir e a origem do percurso suspenso.

Uma prioridade já corrente fica identificada pela eleição e pela origem.
Salvar só a lista de pendentes perderia o ponto de retorno; por isso a captura
é feita debaixo de UMA tomada da tranca do tocador.

O volume continua vindo dos ajustes da corrida actual. Não se restaura mudo,
janella de video, mistura de partes ou estado visual do navegador. O arquivo
conserva a reprodução do tocador de audio; não reabre processos externos.

## § II. A precedencia e o interruptor

Faixas passadas na linha de commando têm precedencia sobre a sessão. N'esse
caso o arquivo nem é lido: o pedido explicito do operador arma a reprodução
como já fazia antes. Ao sahir, essa reprodução passa a ser a sessão guardada.

A retomada nasce habilitada. Para impedir tanto a leitura como a gravação,
escreva em `$XDG_CONFIG_HOME/mysong/mysong.conf`, ou no caminho padrão
`~/.config/mysong/mysong.conf`:

```ini
retomar_sessao = nao
```

`sim` habilita novamente. Outro valor produz queixa no `--sonda` e conserva o
padrão. O `--sonda` tambem informa o valor effectivo e sua origem. O arquivo de
ajustes continua sendo lido, não reescripto para guardar sessão.

Desabilitar não apaga o arquivo antigo: habilitar de novo pode recuperar essa
sessão. Quem quiser esquecê-la pode remover `sessao.json` com o programma fechado.

## § III. Restaurar não é carregar e depois correr para pausar

`Tocador::restaura_sessao` valida o estado e prepara a eleição sem mandar tocar
no motor. Só acceita tocador vazio e parado, para não substituir uma reprodução
já em curso. O estado apresentado é Pausado; as batidas do relogio não o trocam
pelo Parado de um motor que ainda não recebeu arquivo.

Antes do primeiro retomar, buscar altera apenas a posição preparada. Retomar
cala o volume d'este motor, carrega a faixa, busca a posição aparada á duração
actual e restitue o volume dos ajustes. O volume do systema não é alterado.
Falha de carga ou de busca conserva o estado preparado para permitir nova
tentativa; uma busca recusada deixa o motor calado e pede pausa.

Escolher outra faixa explicitamente ou avançar começa a nova faixa do principio.
A posição guardada não migra para uma musica diferente. O commando `tocar`
conserva seu sentido de recomeçar a corrente; `retomar` é que usa a posição.

Abrir e fechar sem retomar conserva posição, pendentes, origem e sorteio.
As escutas não contam tempo enquanto a sessão recuperada espera pausada.

## § IV. E se algum arquivo desappareceu

A leitura considera só arquivos regulares ainda existentes. Caminhos relativos
são convertidos em absolutos na gravação, usando o directorio da corrida que os
recebeu. Reabrir a partir de outro directorio não muda o significado da lista.

Cada assento antigo recebe seu assento novo, ou a marca de ausente. Esse mesmo
mapa remonta lista, permutação, eleição, prioridades e origem. Nomes repetidos
na lista continuam sendo assentos distintos.

Se a corrente existe, conserva-se sua posição. Se sumiu uma prioridade corrente
mas a origem existe, volta-se á origem pausada, do começo. Se sumiu uma corrente
normal, escolhe-se a proxima sobrevivente no percurso salvo, voltando ao começo
do percurso se preciso, sempre pausada e na posição zero.

Se a origem sumiu mas a corrente sobreviveu, abandona-se a origem impossivel:
a corrente vira a nova referencia normal e os pendentes sobreviventes ficam.
Se nada sobreviveu, abre-se sem reprodução. Uma sessão vazia não sobrescreve a
anterior ao sahir, o que tambem protege acervos temporariamente desmontados.

## § V. A escripta e os limites

A gravação faz temporario no mesmo directorio, em modo 0600. Escreve todos os
bytes, trata interrupção de escripta, sincroniza e fecha antes do `rename` que
substitue o destino. Falha anterior á substituição conserva o arquivo antigo
e remove o temporario criado por aquella chamada. Não se apaga arquivo que uma
chamada falhada não chegou a criar.

Erro de leitura ou versão desconhecida deixa o programma abrir sem sessão e
informa a razão. Se nada novo for reproduzido, a sahida não sobrescreve o arquivo
recusado. Erro de gravação é informado e não impede o encerramento.

O formato limita-se a quatro MiB e dez mil faixas. Posição e duração precisam
ser finitas, não negativas e de até dez annos em segundos, para que corrupção
numerica não chegue ás conversões da tela. Indices precisam ser inteiros validos,
a ordem embaralhada precisa ser permutação completa e prioridades pendentes não
podem repetir assento. Estado invalido é recusado antes de alterar a fila.

Esta versão grava na sahida normal, depois de esperar a cadencia dos serviços.
Não ha checkpoint periodico: encerramento forçado ou falta de energia podem
perder o progresso desde a ultima sahida normal. O `rename` evita publicar JSON
pela metade; não se promette durabilidade contra toda falha de energia.

## § VI. A bateria

As provas usam motor que registra chamadas e pasta temporaria. Conferem
restauração sem carga, posição conservada nas batidas pausadas, ordem de carga e
busca ao retomar, volume actual, falhas recuperaveis, precedencia de argumentos,
interruptor de configuração, JSON hostil ou truncado, indices corrompidos,
permutação preservada, remapeamento de arquivos removidos, caminho relativo,
regravação sem retomar, permissões e falha de substituição do arquivo.

Nenhuma prova precisa tocar som ou consultar a rede.
