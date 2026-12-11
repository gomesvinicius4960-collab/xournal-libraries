# Xournal Libraries

Fork do [Xournal++](https://github.com/xournalpp/xournalpp) que traz ferramentas e bibliotecas do [Excalidraw](https://excalidraw.com/) para um editor de anotações com caneta, documentos PDF e arquivos `.xopp`. A borracha no modo **Padrão** remove apenas os trechos atingidos de um traço.

## Recursos do fork

| Recurso | Como usar |
| --- | --- |
| Colagem editável | Copie os objetos no Excalidraw e pressione `Ctrl+V` no Xournal Libraries. Formas e linhas entram como traços nativos, textos continuam editáveis e imagens incorporadas em PNG, JPEG e WebP podem ser movidas e redimensionadas. |
| Bibliotecas | Abra **Ferramentas → Bibliotecas do Excalidraw** (`Ctrl+Shift+J`) e escolha um arquivo `.excalidrawlib`. O botão **Baixar bibliotecas** abre o catálogo, e os itens mais usados aparecem como atalhos no seletor. |
| Textura do traço | Em **Ferramentas → Textura do traço**, escolha **Limpo**, **À mão livre** ou **Tremido**. Em **Personalizar textura**, ajuste o desvio e o espaçamento das ondas. As propriedades podem ser alteradas em traços já desenhados. |
| Aparência e organização | Ajuste o fundo, a opacidade e os cantos de polígonos simples. No menu **Editar**, alinhe, distribua, reordene ou duplique a seleção. |
| Losango, nota adesiva e balde | Use `Ctrl+9`, `Ctrl+Shift+N` e `Ctrl+Shift+B`, respectivamente. O balde preenche regiões fechadas por traços visíveis e preserva vazios internos. |

### Grupos, quadros e setas

- Use **Selecionar objeto** para mover um grupo inteiro. Pressione `Alt` ao clicar para selecionar um item individual.
- Quadros importados preservam o contorno, o título e os objetos associados. A importação reúne grupos aninhados no grupo externo. O recorte pelo contorno do quadro ainda está pendente.
- Ao arrastar um objeto vinculado na mesma camada, a ponta da seta acompanha o movimento. Os vínculos são salvos no `.xopp` e funcionam com desfazer e refazer. Redimensionamento, rotação e mudanças de camada ainda ficam fora desse comportamento.

## Compilar a partir do código-fonte

Siga o guia de dependências do seu sistema. A colagem de objetos e a importação de bibliotecas usam **JSON-GLib**. No Debian ou Ubuntu, instale também o pacote `libjson-glib-dev` antes de configurar o CMake.

- [Guia para Linux](readme/LinuxBuild.md)
- [Guia para macOS](readme/MacBuild.md)
- [Guia para Windows](readme/WindowsBuild.md)

Com as dependências instaladas, execute na raiz do repositório em Linux:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DENABLE_CPPTRACE=OFF -DCMAKE_INSTALL_PREFIX="$HOME/.local"
cmake --build build
cmake --install build
```

Para usar a versão compilada, abra `~/.local/bin/xournalpp`. Os guias e instaladores do projeto original descrevem os recursos do Xournal++; para usar os recursos deste fork, compile a partir deste repositório.

## Sobre o projeto

Este fork é derivado do Xournal++ e mantém a licença [GPL-2.0 ou posterior](LICENSE). Consulte o [manual do Xournal++](https://xournalpp.github.io/guide/overview/), o [README original em inglês](README.upstream.md) e as [orientações para contribuir](CONTRIBUTING.md).
