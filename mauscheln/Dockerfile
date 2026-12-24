FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends gcc make libc6-dev && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY Makefile ./
COPY src ./src
COPY include ./include
RUN make
FROM debian:bookworm-slim
WORKDIR /app
COPY --from=build /app/build/mauscheln ./mauscheln
COPY web ./web
USER 65534:65534
EXPOSE 8080
ENTRYPOINT ["/app/mauscheln", "--bind", "0.0.0.0", "--port", "8080"]
