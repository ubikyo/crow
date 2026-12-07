ARG ESPHOME_VERSION=stable

FROM ghcr.io/esphome/esphome:${ESPHOME_VERSION}

USER root

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        git \
        curl \
        ca-certificates \
        make \
    && rm -rf /var/lib/apt/lists/*

HEALTHCHECK NONE

ENTRYPOINT []

CMD ["sleep", "infinity"]