# Mapa do código e dos testes

Os caminhos da tabela são relativos à raiz do checkout.

| Recurso | Comece por | Acompanhe em |
| --- | --- | --- |
| Menus, nomes de comandos e tradução | `ui/mainmenubar.xml` | `src/core/control/actions/ActionProperties.h`, `src/core/enums/Action.enum.h`, `po/pt_BR.po` |
| Colagem Excalidraw | `src/core/control/ClipboardHandler.cpp`, `src/core/control/ExcalidrawImport.cpp` | `src/core/control/Control.cpp`, procure `clipboardPasteObjects` |
| Bibliotecas Excalidraw | `src/core/control/ExcalidrawLibrary.cpp` | `src/core/control/Control.cpp`, `README.md` |
| Seleção, grupos, setas e organização | `src/core/control/tools/EditSelection.cpp`, `src/core/control/tools/EditSelectionContents.cpp` | `src/core/model/Element.h`, `src/core/control/ExcalidrawImport.cpp`, `src/core/control/Control.cpp` |
| Borracha parcial | `src/core/control/tools/EraseHandler.cpp` | `src/core/model/Stroke.cpp`, `src/core/undo` |
| Textura, borda, opacidade e padrões de linha | `src/core/model/LineStyle.h`, `src/core/model/StrokeStyle.cpp` | `src/core/view/StrokeView.cpp`, `src/core/control/Control.cpp` |
| Balde, camadas e hachuras | `src/core/control/tools/BucketFill.cpp` | `src/core/model/LineStyle.h`, `src/core/view/StrokeView.cpp`, `src/core/control/Control.cpp` |
| Paleta e favoritos | `src/core/gui/toolbarMenubar/model/CustomPalette.cpp`, `palettes/xournal.gpl` | `src/core/control/ToolHandler.cpp`, `ui/xournalpp.css`, `skills/visual-moderno` |
| Símbolos, modelos e edição de fórmulas | `src/core/control/tools/MathSymbols.cpp`, `src/core/control/LatexController.cpp` | `src/core/control/tools/TextEditor.cpp`, `src/core/model/TexImage.h` |
| Texto ou fórmula para traços ou PNG | `src/core/control/tools/TextConversion.cpp` | `src/core/control/Control.cpp`, procure `convertTextSelection` |
| Painel HTML e JavaScript | `src/core/gui/EmbeddedWebPanel.cpp`, `src/core/model/EmbeddedWebPage.h` | `src/core/gui/MainWindow.cpp`, `src/core/control/Control.cpp`, `src/core/model/XojPage.h`, `CMakeLists.txt` |
| Carregar e salvar XOPP | `src/core/control/xojfile/LoadHandler.cpp`, `src/core/control/xojfile/SaveHandler.cpp` | `src/core/control/xojfile/XmlParser.cpp`, `test/files/packaged_xopp`, `test/unit_tests/control` |

## Verificação rápida

- Procure o comando em `ui/mainmenubar.xml` e resolva sua ação em `ActionProperties.h`.
- Compile os alvos `test-units` e `test-gtk-integration`. Execute ambos no diretório de build e use Xvfb para o segundo quando necessário.
- Para Excalidraw, confira se formas e texto continuam editáveis após salvar. Para estilos, confira ida e volta do XOPP e desfazer. Para matemática, confira a borracha padrão e a restauração da fórmula original. Para o painel web, teste JavaScript embutido e separado, troca de página e reabertura do caderno.
- Para documentação, comece por `readme/GuiaDoProjeto.md`. As capturas reais do aplicativo ficam em `readme/exemplos`.
