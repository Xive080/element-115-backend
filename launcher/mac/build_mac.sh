#!/bin/bash
# build_mac.sh: compila el extractor y lo deja en launcher/mac/out/Element115Setup (binario suelto para pruebas; la .app se arma despues)
cd "$(dirname "$0")" && mkdir -p out && swiftc -O -o out/Element115Setup Element115Setup.swift && echo "compilado: $PWD/out/Element115Setup"
