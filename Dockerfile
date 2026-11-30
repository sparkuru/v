FROM eclipse-temurin:21-jdk-noble@sha256:dc333cdac241f073941f043792f2a2f9b790bfe7cd98ef2843c08880986708de

RUN apt-get update \
    && apt-get install -y --no-install-recommends \
        fontconfig \
        fonts-dejavu-core \
        git \
        python3 \
        unzip \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app
CMD ["bash"]
