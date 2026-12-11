# Guia do Xournal Libraries

O Xournal Libraries é um fork do Xournal++ para combinar anotações a caneta, PDFs, diagramas, exercícios matemáticos e páginas interativas no mesmo caderno `.xopp`.

## Fluxos de uso

| Tarefa | Caminho |
| --- | --- |
| Anotar e apagar por partes | Desenhe com a caneta. Na borracha, use o modo **Padrão** para apagar só a região atingida. |
| Trazer um diagrama | Copie os objetos no Excalidraw e cole com **Ctrl+V**. Use as ferramentas nativas de seleção, alinhamento, distribuição e ordem das camadas. |
| Inserir um item de biblioteca | Abra **Ferramentas → Bibliotecas do Excalidraw**, escolha um arquivo `.excalidrawlib` e insira um item. O seletor dá acesso aos itens mais usados e ao catálogo. |
| Escolher a aparência do traço | Use **Ferramentas → Textura do traço** para escolher Limpo, À mão livre ou Tremido e ajustar desvio e espaçamento. Use **Personalizar padrão de linha** para informar segmentos, como `6 3 1 3`. |
| Preencher uma região | Abra as configurações do balde e escolha sólido, hachuras paralelas, cruzadas ou pontos. Ajuste opacidade, espaçamento, ângulo e largura. Use borda de largura zero para exibir só o preenchimento. |
| Sobrepor preenchimentos | Organize-os em camadas e ajuste a opacidade. A opção de limitar os contornos à camada ativa permite usar as bordas dessa camada como referência. |
| Reutilizar cores | Abra **Ferramentas → Paleta de cores**. A grade oferece 32 cores básicas e entrada hexadecimal. O topo mostra até dez personalizadas por frequência de uso, com desempate pela aplicação mais recente. |
| Inserir matemática | Abra **Ferramentas → Símbolos matemáticos**. Insira Unicode no texto ou abra um modelo LaTeX para editar a expressão e conferir a prévia. |
| Apagar parte de texto ou fórmula | Selecione o objeto e use **Editar → Converter texto ou LaTeX em traços apagáveis**. O contorno visual é aproximado por traços agrupados. Use **Desfazer** para recuperar o original editável. A conversão para PNG transparente aparece no mesmo menu. |
| Usar uma página interativa | Na página desejada, use **Ferramentas → Página interativa → Anexar HTML**. Escolha um HTML e, se necessário, um JavaScript referenciado pelo nome no HTML. Use **Abrir HTML anexado** nas próximas sessões. |

## Como os dados são guardados

- Formas, linhas e textos convertidos do Excalidraw viram elementos nativos. Imagens incorporadas são mantidas como imagens. Grupos aninhados são reunidos sob o grupo externo. Quadros preservam contorno, título e associação, com recorte ainda pendente. Pontas de setas vinculadas acompanham o deslocamento de objetos na mesma camada. Redimensionamento, rotação e troca de camada ficam fora desse vínculo dinâmico.
- Opções de traço, padrões do balde, grupos importados e elementos resultantes das conversões são gravados no `.xopp`. As cores personalizadas mais usadas ficam na configuração local em `custom-colors.ini`, separadas do caderno.
- A página armazena os dados do HTML e do script em atributos Base64 do XML do `.xopp`. O carregador valida UTF-8 e limita cada arquivo a 2 MiB. A interface importa um HTML e, opcionalmente, um arquivo `.js`.
- Ao abrir o painel, o WebKitGTK usa um contexto efêmero e um esquema de URLs interno. O painel entrega os recursos do anexo e aplica restrições de navegação, acesso a arquivos, rede, permissões e downloads. O código só é executado quando o painel é aberto. Histórico e valores mantidos em memória pelo HTML são reiniciados ao fechar o painel. O PDF do caderno exporta as anotações. Relatórios web usam a impressão própria do HTML quando implementada.

## Compilação e verificação

Use os [guias de compilação](../README.md#compilar-a-partir-do-código-fonte) para configurar as dependências do sistema. No Debian ou Ubuntu, `libjson-glib-dev` habilita a importação Excalidraw. Para páginas interativas, instale `libwebkit2gtk-4.1-dev` com WebKitGTK 4.1 versão 2.38 ou posterior. O CMake oferece `-DENABLE_EMBEDDED_WEB=OFF` para compilar sem o painel. Fórmulas diagramadas dependem da instalação LaTeX configurada no aplicativo.

Com os testes habilitados, execute a suíte unitária e a suíte GTK no diretório de build. No Linux sem uma sessão gráfica, use Xvfb para a segunda:

```bash
cmake --build . --target test-units test-gtk-integration
./test/test-units
xvfb-run -a dbus-run-session -- ./test/test-gtk-integration
```

Para conferir o painel manualmente, anexe um HTML com um botão que atualiza um valor. Acione o botão, salve o caderno, navegue para outra página e confirme que o painel fechou. Reabra o caderno e o anexo. Repita com o JavaScript em um arquivo separado. Os testes na nuvem também confirmaram a persistência dos bytes originais e o funcionamento de um script separado.

O [mapa da habilidade](../skills/xournal-libraries/references/mapa.md) aponta os arquivos de interface, controle, modelo e persistência por recurso.
