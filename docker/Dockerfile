# SOC-Collect — environnement Linux de développement et de recette.
# Utile sous Windows (sans WSL Ubuntu) : mêmes outils que la CI GitHub Actions.
#
#   docker build -t soc-collect-dev docker
#   docker run --rm -it -v "$PWD":/src -w /src soc-collect-dev bash
#
FROM ubuntu:24.04

ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
        build-essential make valgrind netcat-openbsd procps util-linux \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /src
