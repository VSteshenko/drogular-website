# Stage E.2C — Docker BuildKit, build context = repository root.
# Build targets: website and mini-store. This file does not run deployment.
FROM ubuntu:24.04 AS builder
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates build-essential cmake ninja-build git pkg-config \
    libssl-dev libjsoncpp-dev uuid-dev zlib1g-dev python3 \
    && rm -rf /var/lib/apt/lists/*

# Keep the C++ HTTP dependency aligned with Website CI.
ARG DROGON_REF=v1.9.13
RUN git clone --depth 1 --branch "${DROGON_REF}" --recurse-submodules \
    https://github.com/drogonframework/drogon.git /tmp/drogon-src \
    && cmake -S /tmp/drogon-src -B /tmp/drogon-build -G Ninja \
       -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/opt/drogon \
       -DBUILD_SHARED_LIBS=OFF -DBUILD_EXAMPLES=OFF -DBUILD_CTL=OFF \
       -DBUILD_ORM=OFF -DBUILD_BROTLI=OFF -DBUILD_YAML_CONFIG=OFF \
       -DBUILD_TESTING=OFF \
    && cmake --build /tmp/drogon-build --parallel 2 \
    && cmake --install /tmp/drogon-build

WORKDIR /src
COPY . /src
RUN cmake -S /src -B /build -G Ninja \
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/drogon \
      -DDROGULAR_WEBSITE_BUILD_TESTS=OFF \
      -DDROGULAR_WEBSITE_BUILD_MINI_STORE_DEMO=ON \
    && cmake --build /build --parallel 2 \
    && test -f /build/website-docs/v0.27.1/README.md \
    && test -f /build/generated/mini_store_demo_overlay/templates/demo_welcome.html \
    && test -f /build/generated/mini_store_demo_overlay/public/demo-controls.css

# Runtime system packages match Ubuntu 24.04 and do not include a compiler,
# Git, the checked-out Drogular sources or any deploy credentials.
FROM ubuntu:24.04 AS runtime-base
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates curl libssl3t64 libjsoncpp25 libuuid1 zlib1g libstdc++6 \
    && rm -rf /var/lib/apt/lists/*
USER 10001:10001

FROM runtime-base AS website
COPY --from=builder /build/drogular_website /usr/local/bin/drogular_website
# Fail the image build if the runtime cannot resolve a required library.
# MD4C must not appear in ldd: it is linked statically into the website.
RUN set -eu; \
    ldd /usr/local/bin/drogular_website > /tmp/website-ldd; \
    cat /tmp/website-ldd; \
    ! grep -Eq 'not found|libmd4c(-html)?\.so' /tmp/website-ldd; \
    rm /tmp/website-ldd
COPY --from=builder /src/templates/ /opt/drogular/website/templates/
COPY --from=builder /src/public/ /opt/drogular/website/public/
COPY --from=builder /src/resources/ /opt/drogular/website/resources/
COPY --from=builder /build/website-docs/ /opt/drogular/website/website-docs/
WORKDIR /opt/drogular/website
ENV DROGULAR_WEBSITE_DOCS_ROOT=/opt/drogular/website/website-docs
EXPOSE 8080
HEALTHCHECK --interval=30s --timeout=5s --start-period=30s --retries=3 \
    CMD curl --fail --silent --show-error --max-time 3 http://127.0.0.1:8080/health/ready >/dev/null || exit 1
CMD ["/usr/local/bin/drogular_website", "--env", "production", "--port", "8080"]

FROM runtime-base AS mini-store
COPY --from=builder /build/drogular_mini_store_demo /usr/local/bin/drogular_mini_store_demo
COPY --from=builder /build/generated/mini_store_demo_overlay/ /opt/drogular/mini-store/overlay/
WORKDIR /opt/drogular/mini-store
ENV MINISTORE_DEMO_ENV=production \
    MINISTORE_DEMO_PORT=8083 \
    MINISTORE_DEMO_CONTENT_ROOT=/opt/drogular/mini-store/overlay
EXPOSE 8083
HEALTHCHECK --interval=30s --timeout=5s --start-period=30s --retries=3 \
    CMD curl --fail --silent --show-error --max-time 3 http://127.0.0.1:8083/health/ready >/dev/null || exit 1
CMD ["/usr/local/bin/drogular_mini_store_demo"]
