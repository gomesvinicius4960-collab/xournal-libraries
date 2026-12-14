# Xournal Libraries

![Xournal Libraries, anotações, diagramas e bibliotecas editáveis. A capa reúne preto, cinzas frios, azuis e rosas.](readme/exemplos/capa.png)

Fork do [Xournal++](https://github.com/xournalpp/xournalpp) que traz ferramentas e bibliotecas do [Excalidraw](https://excalidraw.com/) para um editor de anotações com caneta, documentos PDF e arquivos `.xopp`. A borracha no modo **Padrão** remove apenas os trechos atingidos de um traço.

## Recursos do fork

| Recurso | Como usar |
| --- | --- |
| Colagem editável | Copie os objetos no Excalidraw e pressione `Ctrl+V` no Xournal Libraries. Formas e linhas entram como traços nativos, textos continuam editáveis e imagens incorporadas em PNG, JPEG e WebP podem ser movidas e redimensionadas. |
| Bibliotecas | Abra **Ferramentas → Bibliotecas do Excalidraw** (`Ctrl+Shift+J`) e escolha um arquivo `.excalidrawlib`. O botão **Baixar bibliotecas** abre o catálogo, e os itens mais usados aparecem como atalhos no seletor. |
| Textura do traço | Em **Ferramentas → Textura do traço**, escolha **Limpo**, **À mão livre** ou **Tremido**. Em **Personalizar textura**, ajuste o desvio e o espaçamento das ondas. As propriedades podem ser alteradas em traços já desenhados. |
| Aparência e organização | Ajuste o fundo, a opacidade e os cantos de polígonos simples. No menu **Editar**, alinhe, distribua, reordene ou duplique a seleção. |
| Losango, nota adesiva e balde | Use `Ctrl+9`, `Ctrl+Shift+N` e `Ctrl+Shift+B`, respectivamente. O balde preenche regiões fechadas por traços visíveis e preserva vazios internos. |

## Exemplos na prática

### Paleta de cores

Abra **Ferramentas → Paleta de cores**. As **32 cores básicas** incluem preto puro, azuis, rosas e cinzas frios. Você pode escolher um tom pelo seletor ou inserir um código como `#1F6FEB`. As dez cores personalizadas aplicadas com mais frequência ficam no topo, com desempate pelo uso mais recente. O histórico é mantido ao reiniciar o aplicativo.

![Seletor de cores do Xournal Libraries com dez cores personalizadas no topo, seguida da grade de cores básicas e do campo hexadecimal.](readme/exemplos/paleta.png)

### Preenchimentos em camadas

Abra **Ferramentas → Configurações do balde de preenchimento** (`Ctrl+Alt+B`). Escolha entre sólido, hachuras paralelas, hachuras cruzadas e pontos. Ajuste a cor, a opacidade, o ângulo, o espaçamento e a espessura das hachuras. Defina a largura da borda em **0** para deixar somente o preenchimento.

Para sobrepor preenchimentos, use camadas diferentes e ajuste a opacidade de cada preenchimento. Se quiser restringir o contorno de referência, marque **Usar apenas os limites da camada ativa**. A mesma janela permite editar um preenchimento existente após selecioná-lo.

![Configurações do balde ao lado de uma região azul preenchida que preserva uma abertura interna.](readme/exemplos/balde.png)

### Padrões de linha

Use **Ferramentas → Personalizar padrão de linha** para escolher um padrão predefinido ou informar comprimentos em pontos. Por exemplo, `6 3 1 3` alterna um traço de 6 pontos, um intervalo de 3, um traço de 1 e outro intervalo de 3. O balde também aceita esses padrões em suas configurações.

![Janela de padrão de linha com uma sequência personalizada e uma região hachurada ao fundo.](readme/exemplos/padrao-de-linha.png)

### Modo Diagrama

Em **Ferramentas → Modo Diagrama**, a barra compacta reúne seleção, formas, seta, linha, caneta, texto, borracha e bibliotecas. A seleção abre as propriedades à esquerda. O botão de pasta abre a biblioteca à direita, com pesquisa e miniaturas. Importe arquivos `.excalidrawlib` para reutilizar objetos em qualquer página.

Com uma seta selecionada no Modo Diagrama, arraste as extremidades e dobras diretamente na página. Uma extremidade reposicionada perde o vínculo anterior. O editor avançado continua acessível com **Ctrl+Enter**.

Os níveis **Limpo**, **À mão livre** e **Tremido** usam os valores 0, 1 e 2 do Excalidraw. O Xournal adapta para Cairo a geração de segmentos e de cantos do [Sloppy](https://github.com/excalidraw/excalidraw/tree/3eeb602/packages/sloppy). A semente é salva no caderno e mantém a aparência de cada objeto estável.

### Setas e propriedades do traço

Ao concluir um desenho, o objeto fica selecionado e o painel lateral de propriedades abre automaticamente. Ajuste a espessura, o padrão, a textura e a opacidade diretamente nessa seleção. Para setas, o painel também mostra o tipo de percurso e as duas pontas. Pressione **Esc** para encerrar a seleção. Para desenhar continuamente com a mesma ferramenta, desative **Ferramentas → Selecionar desenho ao concluir**.

Escolha **Desenhar seta** e abra **Ferramentas → Propriedades do traço e da seta**. O painel reúne cor, espessura, padrão de linha, textura e opacidade. Para setas, há rotas retas, curvas e em cotovelo, com pontas independentes. Durante o desenho, **Shift** usa a rota em cotovelo e **Ctrl** usa a curva. Comece ou termine perto da borda de uma forma na camada ativa para vinculá-la. Segure **Alt** para desenhar sem esse encaixe.

Selecione uma seta e pressione **Ctrl+Enter** para editar. Na prévia, arraste um ponto, clique duas vezes para adicionar uma dobra ou use o botão direito para removê-la. As coordenadas também podem ser digitadas em pares `x y`. Se você reposicionar uma extremidade pelo editor, o vínculo daquela ponta é desfeito. A espessura de novos traços continua na barra de ferramentas.

### Colagem editável do Excalidraw

O exemplo mostra um conjunto importado e selecionado no Xournal Libraries. Você pode separar a seleção para editar formas e textos individualmente.

![Formas geométricas e texto importados do Excalidraw e selecionados no Xournal Libraries.](readme/exemplos/colagem-editavel.png)

### Grupos, quadros e setas

- Use **Selecionar objeto** para mover um grupo inteiro. Pressione `Alt` ao clicar para selecionar um item individual.
- Quadros importados preservam o contorno, o título e os objetos associados. A importação reúne grupos aninhados no grupo externo. O recorte pelo contorno do quadro ainda está pendente.
- Ao arrastar um objeto vinculado na mesma camada, a ponta da seta acompanha o movimento. Os vínculos são salvos no `.xopp` e funcionam com desfazer e refazer. Redimensionamento, rotação e mudanças de camada ainda ficam fora desse comportamento.

## Símbolos matemáticos e conversão

Em **Ferramentas → Símbolos matemáticos**, escolha símbolos de conjuntos, lógica, cálculo, alfabeto grego e outras categorias. Insira expressões como `∀x ∈ ℝ` como texto Unicode editável. Para frações, matrizes, integrais e outras fórmulas diagramadas, escolha um **Modelo LaTeX** e ajuste o código no editor. Os modelos usam a instalação LaTeX configurada no Xournal Libraries.

![Paleta de símbolos com a categoria de conjuntos e lógica e o seletor de modelos LaTeX.](readme/exemplos/simbolos-matematicos.png)

![Modelo de fração no editor LaTeX com prévia e código editável.](readme/exemplos/modelo-latex.png)

Selecione um objeto de texto ou LaTeX e escolha uma conversão no menu **Editar**:

| Opção | Resultado |
| --- | --- |
| **Converter texto ou LaTeX em traços apagáveis** | Reconstrói o objeto com segmentos vetoriais finos e agrupados, na mesma posição da página. Use a borracha no modo **Padrão** para remover apenas a região atingida. |
| **Converter texto ou LaTeX em imagem** | Substitui o objeto por um PNG transparente incorporado ao arquivo `.xopp`. |

Use **Desfazer** logo após a conversão para recuperar o objeto original com seu texto ou código LaTeX editável.

## Páginas interativas com HTML e JavaScript

Abra **Ferramentas → Página interativa → Anexar HTML** na página desejada. Selecione um HTML UTF-8. Para um script separado, selecione também um arquivo `.js` na mesma janela e referencie seu nome no HTML, por exemplo `<script src="exemplo.js"></script>`. Scripts e estilos incluídos no próprio HTML funcionam diretamente. Cada arquivo pode ter até 2 MiB.

O painel usa WebKitGTK e fica ao lado da área de anotações. O HTML e o script são salvos no `.xopp`. Ao reabrir o documento, use **Abrir HTML anexado** para executá-los novamente. Dados mantidos em memória pelo HTML duram até o painel fechar. O painel funciona com conteúdo local do documento, com acesso à rede e ao sistema de arquivos bloqueado. A exportação do caderno para PDF inclui as anotações da página. Para imprimir um relatório interativo, use o comando de impressão do próprio HTML, se disponível.

O recurso requer **WebKitGTK 4.1 (2.38 ou posterior)**. No Debian ou Ubuntu, instale `libwebkit2gtk-4.1-dev` antes de compilar. Uma compilação sem WebKitGTK pode preservar os anexos em documentos, e a visualização fica indisponível.

## Compilar a partir do código-fonte

O [guia de instalação em português](readme/Instalacao.md) cobre Pop!_OS, Ubuntu e Debian, macOS e Windows. Ele inclui as dependências do fork, os comandos de compilação e instalação e a forma de abrir o binário correto.

## Identidade visual reutilizável

A habilidade [`visual-moderno`](skills/visual-moderno/SKILL.md) reúne a estrutura de cartões, os papéis de cor em temas claro e escuro e regras de composição para interfaces, fluxogramas e documentação. Os valores hexadecimais e as medidas estão na [referência visual](skills/visual-moderno/references/paleta.md).

## Documentação do fork

- [Guia do projeto](readme/GuiaDoProjeto.md) com os fluxos de uso, o formato dos dados, as dependências e a validação.
- [Habilidade `xournal-libraries`](skills/xournal-libraries/SKILL.md) com um mapa enxuto do código para localizar cada recurso.

## Sobre o projeto

Este fork é derivado do Xournal++ e mantém a licença [GPL-2.0 ou posterior](LICENSE). Consulte o [manual do Xournal++](https://xournalpp.github.io/guide/overview/), o [README original em inglês](README.upstream.md) e as [orientações para contribuir](CONTRIBUTING.md).
