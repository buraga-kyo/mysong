# Da conducção dos serviços e das acções da Casa

O som precisa continuar quando nenhum quadro novo se desenha. Por isso a
applicação tem casa propria em `src/aplicacao`: possui os recursos, conduz os
trabalhadores e pulsa os serviços sem pedir licença ao desenho da janella.

## § I. Quem possui o quê

`ServicosDaAplicacao` reúne motor, tocador, analisador, MPRIS, bibliotheca,
listas, projector, estaleiro, socket, escutas, acções, trabalhadores e relogio
dos serviços. O navegador, o foco, os prompts, as imagens e a animação pertencem
á TUI. Nenhum trabalhador recebe referencia para estado visual da janella.

O arranque conserva os recuos da Casa: motor ou pasta indisponivel deixam
`erro_fatal`; espectro, MPRIS e socket indisponiveis declaram a razão e deixam
os demais serviços trabalhar. Os nomes dos caminhos e os ajustes conservam
a resolução que já tinham.

A ordem das declarações é tambem ordem de vida. C++ desfaz de baixo para cima:
a cadencia acaba primeiro; trabalhadores antes dos serviços emprestados;
MPRIS antes das acções; acções antes do projector; tocador antes do motor.
A janella toma os serviços por referencia e os deixa vivos até terminar suas
ultimas tarefas visuaes, incluindo a leitura de onda da faixa.

## § II. Dous relogios e duas responsabilidades

`CadenciaDosServicos` dá a primeira batida immediatamente e espera cinquenta
milesimos depois de cada chamada. O intervalo não depende da visibilidade do
terminal nem da trava da animação. Não tenta recuperar atraso com rajada de
batidas. Uma batida faz, nesta ordem:

1. Bombeia o tocador, incluindo avisos e fim natural da faixa.
2. Entrega o retracto resultante ás escutas.
3. Atende clientes do socket, quando elle existe.
4. Consome a noticia de baixa concluida.
5. Pulsa analisador e MPRIS.
6. Pede varredura quando houve baixa concluida.

Uma ordem do socket chega depois da observação das escutas; será observada
por ellas na batida seguinte, como no laço anterior. `inicia_batidas()` não
abre um segundo relogio se o primeiro já existe. Não se chama `pulsa()` á mão
emquanto a cadencia corre: socket e MPRIS têm um unico fio de atendimento.

O relogio visual permanece na TUI. Observa dimensões, visibilidade, retratos,
gerações dos correios e animação; só pede quadro quando convem. Nenhum som,
consulta de rede, atendimento de socket ou gravação de escuta depende d'elle.
Separar as cadencias não cria, por si só, uma opção de execução sem interface.

## § III. Busca, catálogo e playlists

Cada trabalhador possui seu fio, sua campainha, seu pedido pendente e seu
correio. A encommenda copia todos os dados que precisa: termo e fonte na busca,
endereço no catálogo, endereço e fonte nas playlists. Não se lê de volta uma
variavel da interface no meio da consulta.

Cada pedido recebe numero crescente. Um pedido novo cancela a consulta activa,
substitue o pedido pendente e limpa resposta que a tela ainda não colheu.
Comparar pelo numero impede o defeito de A, depois B, depois A: a primeira
resposta A continua antiga, embora o endereço ou termo seja igual ao ultimo.
Resultados e excepções passam pela mesma guarda antes de entrar no correio.

Publicar e invalidar tomam a mesma tranca. Pedir e colher pertencem ao fio da
interface; o relogio visual só consulta a geração para pedir repintura. Prompts
e menus podem adiar a aplicação dos resultados sem interromper o trabalhador.

Spotify usa busca local no catálogo já importado. O trabalhador da busca de
rede não consulta essa fonte. O trabalhador do catálogo lê a lista do Spotify;
o das playlists enumera YouTube e YouTube Music, convertendo URLs em pedidos
de baixa na ordem em que vieram. Enumerar não baixa: a interface aplica o
resultado e encommenda as faixas quando essa era a intenção do operador.

A intenção de baixar catálogo e a de baixar playlist têm lembranças separadas.
Importar catálogo apenas para conferir desarma a baixa que acompanhava o pedido
anterior desse catálogo. Consulta vazia, falha de rede e excepção conservam seus
recados distintos.

O contexto de cancelamento acompanha a consulta inteira. O executor do nucleo
consulta a bandeira e termina o grupo do yt-dlp. No catálogo, o curl a verifica
antes da ligação, pelo callback de progresso e antes de publicar o resultado.
A interrupção não é instantanea: resolução e ligação obedecem ao transporte e
ao prazo já configurado. Consultas substituidas na bateria precisam respeitar
a bandeira; C++ não mata á força uma funcção arbitraria.

## § IV. A varredura pede outra regra

`TrabalhadorDaVarredura` copia banco e raiz; toma emprestado o estaleiro. A
primeira corrida já nasce pedida. Pedidos que chegam durante a obra fundem-se
em UMA passagem seguinte. Não se abandona uma reconstrução apenas porque outra
foi pedida: uma baixa terminada no meio precisa dessa passagem seguinte.

Antes de começar, o trabalhador copia os registros que já aguardavam indexação.
Depois percorre o acervo por passos. Só publica contagem, registros e noticia
de acervo novo depois de concluir. A interface reabre a bibliotheca e confere
os arquivos antes de confirmar as baixas no estaleiro.

A tranca do acervo impede renomear etiquetas durante a reconstrução. A tela
tenta tomá-la sem esperar e mostra o aviso quando a varredura está trabalhando.
Encerrar pede abandono entre passos; o temporario é desfeito pela varredura,
preservando o índice anterior. Excepção produz aviso e deixa tentar de novo.

## § V. Uma intenção de reprodução tem uma só casa

`AcoesDeReproducao` é partilhada por teclado, rato, MPRIS e protocolo do socket.
As entradas traduzem seus argumentos; a casa decide o destino. O tocador
continua dono das regras da fila, dos modos e do aparo de volume e posição.

| Intenção | Destino |
| --- | --- |
| Pausar, retomar e alternar pausa | Projector quando vivo; tocador nos demais casos |
| Buscar posição ou deslocamento | Mesmo destino da pausa; deslocamento de video continua relativo |
| Alterar volume | Mesmo destino da pausa, aparado entre zero e cem |
| Tocar lista, eleger faixa, próxima e anterior | Fila do tocador |
| Embaralhar e repetir | Modos do tocador |
| Mudo | Motor de audio, conservando o contracto anterior |
| Tocar a seguir, retirar e limpar pendentes | Prioridades da fila, com revisão para edições |

Uma tranca da casa serializa decisões compostas entre entradas. Ela não substitue
as trancas dos recursos. O projector e o tocador continuam protegendo seus
proprios estados. Abrir video conserva a transferencia interna: primeiro cala
o audio, depois abre a janella nativa.

No MPRIS, `Seek` é deslocamento com signal e `SetPosition` é posição absoluta.
`Stop` e o verbo `parar` do socket conservam a pausa publicada no contracto.
Agora os commandos remotos de pausa, retomada, busca e volume tambem atingem o
video vivo, como já fazia a interface. Os retratos de estado e os metadados
publicados pelo socket e MPRIS continuam sendo os do tocador de audio; esta
mudança centraliza as acções, sem inventar dados que o projector não consulta.

Quem ergue apenas um tocador de audio pode continuar usando o protocolo e o
MPRIS sem fornecer acções: os adaptadores erguem uma casa local de audio. A
applicação completa fornece a mesma instancia a todas as entradas.

## § VI. Como se encerra sem deixar referencia solta

A janella pede parada visual e espera seu relogio. A applicação encerra a
cadencia, acordando a espera e aguardando a batida activa. Só então grava as
escutas e a sessão de reprodução. Depois cancela e espera os trabalhadores. As tarefas visuaes restantes
terminam antes de a janella desfazer seu estado. O destructor dos serviços
tambem encerra a cadencia antes de destruir seus membros.

Repetir encerramento é consentido. Pedir trabalho depois do encerramento não
abre consulta nova. Nenhum trabalhador usa `detach()`.

## § VII. O que a bateria demonstra

As provas de trabalhadores substituem rede por consultas controladas. Exercitam
resultados, vazios, falhas, excepções, A/B/A, substituição do pedido pendente,
cancelamento activo, resultado ainda não colhido e encerramento ocioso.

As provas da varredura controlam a primeira corrida para pedir outra durante
ella, verificam a tranca do acervo, recuperação de falha e cancelamento sem
publicar índice incompleto. A bateria já existente continua provando a varredura
real, suas transacções e preservação do índice anterior.

A cadencia é provada sem tela, inclusive com espera longa interrompida pelo
encerramento. As acções usam motor e video dublês: conferem fila, bordas, modos,
volume, posição, destino de pausa e retomada, deslocamento de video e retorno
ao audio quando o video fecha. O protocolo é exercitado sobre a mesma casa de
acções. Os dublês não demonstram uma sessão real de Spotify, yt-dlp ou D-Bus.


A fila de prioridades e seu retorno ao percurso estão descritos no
[tractado do tocar a seguir](tocar-a-seguir.md). Os pedidos usam a mesma casa de
acções, sem acrescentar trabalhador ou relogio para escolher a proxima musica.


A [retomada de sessão](retomada-de-sessao.md) pertence á applicação: a TUI entrega
os argumentos no arranque e pede gravação depois de parar a cadencia. A captura
da fila inteira é do tocador; formato, caminhos e substituição atomica são da
peça `aplicacao/sessao`. Restaurar não chama tocar no motor até o primeiro retomar.


Os [recursos musicaes](recursos-musicais.md) accrescentam um banco de gostos
independente do índice. A aplicação recupera a curva do equalizador no arranque;
o motor protege o filtro por rótulo e o tocador só publica curva aceita. Os
paineis de escolha guardam valores e devolvem intenções; a paleta e a ajuda
partilham o catálogo de descrições, sem duplicar execução de commandos.
