# Imagens presentes e loading ASCII

O menu `m` preserva as imagens fora da sua área. Ele começa depois da
miniatura da música. Quando um submenu largo realmente cobre uma imagem,
somente essa região passa à composição em texto, para a imagem nativa não
ficar por cima das opções. Fechar o menu repõe a imagem pela reconciliação
normal; abrir o campo de renomear também conserva as capas.

O loading foi refeito em C++, inspirado no anel tridimensional e nos rastros
de caracteres do [limitn3ss0xf](https://github.com/buraga-kyo/limitn3ss0xf).
Ele aparece no lugar da capa e nas miniaturas durante o redimensionamento.
Não há porcentagem inventada: a legenda indica que a capa está sendo preparada.

As medidas intermediárias permanecem suspensas. Os 300 ms sem mudança
indicam somente que a janela estabilizou; não significam que a capa terminou.
Não há mais um prazo de 600 ms para apagar o loading.

A passagem tem confirmações separadas: preparo concluído para a faixa e a
medida pedidas, quadro com essa capa enviado ao terminal, e ordens nativas
entregues. O lote só vai ao renderizador nativo na volta seguinte do FTXUI,
depois do desenho da capa em células. Essa capa permanece por baixo da imagem
nativa, sem uma transição intermediária para um retângulo vazio.

Cada conjunto de imagens tem uma geração. Confirmação de tamanho antigo é
recusada; a publicação se cancela se a janela mudou outra vez ou ficou oculta.
Ordens incompletas podem ser retomadas, mas um lote concluído não é publicado
novamente a cada quadro. A reexibição do tmux acontece na mudança da cena,
sem a antiga ordem periódica de meio em meio segundo.

O protocolo do Überzug++ não fornece confirmação de pixels apresentados. A
confirmação do MySong é do seu próprio quadro desenhado e da entrega das
ordens. A capa em células dá continuidade visual enquanto a imagem nativa
chega ou quando o backend a esconde; isso evita depender de um tempo estimado.

A conversão com chafa roda num único trabalhador da Galeria. A interface
consulta resultados imutáveis por faixa e tamanho, sem esperar pela conversão.
Pedidos repetidos são deduplicados; a espera comporta no máximo 24 pedidos e
é descartada ao começar outro redimensionamento. Um resultado antigo continua
no seu próprio tamanho, sem substituir a capa da nova medida. Ausência e
falha também concluem o pedido, evitando loading eterno.

Para testar: abra `m` sobre uma música com capa, entre no submenu de playlists
e depois cancele. Abra novamente e escolha renomear, cancelando com Escape.
As miniaturas e a capa do outro painel devem permanecer. Arraste a borda da
janela continuamente: a animação ocupa o lugar das imagens; ao parar, elas
voltam no tamanho final. Repita com a música pausada para conferir que o
loading tem cadência própria e não depende do áudio.

A bateria cobre confirmações atrasadas, janela sem área, entrega incompleta,
publicação única e capas diferentes na mesma pasta. Na prova de terminal, a
conversão foi bloqueada por mais de 600 ms: não houve publicação antecipada.
Após liberar o preparo e estabilizar o tamanho, o receptor registrou uma
reposição e nenhuma nova ordem durante o intervalo parado, inclusive no
cenário controlado de tmux. Esse teste de protocolo não mede o compositor X11.
