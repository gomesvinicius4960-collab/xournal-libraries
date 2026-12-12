# Instalação do Xournal Libraries

O Xournal Libraries é compilado a partir deste repositório. Escolha as instruções do seu sistema. Depois de instalar as dependências, ainda é preciso baixar o código, compilar e instalar o aplicativo.

- [Pop!_OS, Ubuntu e Debian](#pop_os-ubuntu-e-debian)
- [macOS com Homebrew](#macos-com-homebrew)
- [Windows x64 com MSYS2](#windows-x64-com-msys2)

## Pop!_OS, Ubuntu e Debian

### 1. Instale as dependências

```bash
sudo apt update
sudo apt install git build-essential pkg-config cmake ninja-build \
  libgtk-3-dev libpoppler-glib-dev portaudio19-dev libsndfile1-dev \
  libxml2-dev liblua5.4-dev libzip-dev librsvg2-dev gettext help2man \
  libgtksourceview-4-dev libqpdf-dev zlib1g-dev libxi-dev libxext-dev \
  libjson-glib-dev libwebkit2gtk-4.1-dev
```

O JSON-GLib habilita a integração com o Excalidraw. Para páginas interativas, o projeto usa WebKitGTK 4.1, versão 2.38 ou posterior. Se o seu sistema não oferecer esse pacote, omita-o e acrescente `-DENABLE_EMBEDDED_WEB=OFF` na etapa de configuração. Essa compilação pode preservar anexos HTML no caderno, mas não abre o painel interativo.

Para usar os modelos LaTeX, instale também os pacotes abaixo. Caso já tenha o TeX instalado, `kpsewhich standalone.cls` e `kpsewhich scontents.sty` indicam se os componentes usados pelo modelo padrão estão disponíveis.

```bash
sudo apt install texlive-latex-base texlive-latex-extra
```

### 2. Baixe, compile e instale

Se o repositório já estiver no computador, entre na pasta existente e comece pelo primeiro comando `cmake`.

```bash
git clone https://github.com/gomesvinicius4960-collab/xournal-libraries.git
cd xournal-libraries
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DENABLE_CPPTRACE=OFF -DCMAKE_INSTALL_PREFIX="$HOME/.local" &&
cmake --build build &&
cmake --install build
```

A instalação em `~/.local` fica no seu perfil. Abra o binário pelo caminho completo, especialmente se já tiver outra versão do Xournal++ instalada:

```bash
"$HOME/.local/bin/xournalpp"
```

Em **Ferramentas**, confira os comandos **Bibliotecas do Excalidraw**, **Símbolos matemáticos** e **Página interativa**. Para conferir o WebKitGTK antes de compilar, rode `pkg-config --modversion webkit2gtk-4.1`.

## macOS com Homebrew

Instale as ferramentas de linha de comando da Apple com `xcode-select --install` e use o Homebrew para instalar as dependências. Estes passos preparam a compilação local com a integração Excalidraw, o painel web fica desabilitado.

```bash
brew install cmake ninja pkg-config gtk+3 poppler librsvg adwaita-icon-theme \
  libzip portaudio libsndfile gdk-pixbuf qpdf lua gtksourceview4 json-glib gettext help2man
git clone https://github.com/gomesvinicius4960-collab/xournal-libraries.git
cd xournal-libraries
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DENABLE_CPPTRACE=OFF -DENABLE_EMBEDDED_WEB=OFF \
  -DCMAKE_INSTALL_PREFIX="$PWD/build/inst" &&
cmake --build build &&
cmake --install build
./build/inst/bin/xournalpp
```

Para editar e renderizar modelos LaTeX, instale uma distribuição TeX e indique o executável nas preferências do aplicativo.

## Windows x64 com MSYS2

Instale o MSYS2. Abra o terminal **MSYS2 MSYS** e execute `pacman -Syu`. Se o gerenciador solicitar que você feche o terminal, reabra-o e repita a atualização. Depois, abra o terminal **MSYS2 UCRT64** para executar os comandos abaixo. O painel web fica desabilitado nesta compilação.

```bash
pacman -S --needed git make patch mingw-w64-ucrt-x86_64-{toolchain,cmake,ninja,pkgconf,gettext,imagemagick,gtk3,poppler,librsvg,libsndfile,libzip,lua,portaudio,gtksourceview4,qpdf,json-glib}
git clone https://github.com/gomesvinicius4960-collab/xournal-libraries.git
cd xournal-libraries
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DENABLE_CPPTRACE=OFF -DENABLE_EMBEDDED_WEB=OFF &&
cmake --build build
```

Para gerar o instalador, instale o NSIS no local padrão. A partir do mesmo terminal **UCRT64**, execute `./windows-setup/package.sh build` e abra `build/xournalpp-setup.exe`. A versão portátil gerada fica em `build/dist`.
