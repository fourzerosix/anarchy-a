# syntax=docker/dockerfile:1
# anarchy-a image: one static binary on Alpine, non-root, amd64 and arm64.
#
#   docker build -t anarchy-a .
#   docker run --rm -it anarchy-a                      # draw it
#   docker run --rm -it anarchy-a -c -b                # flags go straight on the end
#   docker run --rm anarchy-a -f --plain               # no TTY needed

FROM alpine:3.22 AS build
RUN apk add --no-cache gcc musl-dev make
WORKDIR /src
COPY . .
RUN make LDFLAGS="-static -s" && ./anarchy-a --version

FROM alpine:3.22
LABEL org.opencontainers.image.title="anarchy-a" \
      org.opencontainers.image.description="Draw the Circle-A in your terminal" \
      org.opencontainers.image.source="https://github.com/fourzerosix/anarchy-a" \
      org.opencontainers.image.url="https://fourzerosix.github.io/anarchy-a/" \
      org.opencontainers.image.licenses="GPL-3.0-or-later"
COPY --from=build /src/anarchy-a /usr/local/bin/anarchy-a
COPY --from=build /src/LICENSE /usr/share/licenses/anarchy-a/LICENSE
USER nobody
# Docker does not pass your terminal's color support through, and nearly every terminal has it.
ENV LANG=C.UTF-8 TERM=xterm-256color COLORTERM=truecolor
ENTRYPOINT ["anarchy-a"]
