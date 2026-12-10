FROM gcc:13-bookworm AS build

WORKDIR /app
COPY src ./src
COPY Makefile ./
RUN make kvstore

FROM debian:bookworm-slim

WORKDIR /app
COPY --from=build /app/kvstore /usr/local/bin/kvstore

EXPOSE 6380
VOLUME ["/data"]

CMD ["kvstore", "--host", "0.0.0.0", "--port", "6380", "--aof", "/data/kvstore.aof"]
