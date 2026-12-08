# Builds and tests the core library on Linux. The desktop app needs a display and a GPU,
# so it is not run here; the image exists to get the same build anywhere with one command.

FROM ubuntu:24.04 AS toolchain
RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      g++ cmake ninja-build git ca-certificates python3-pip \
 && rm -rf /var/lib/apt/lists/*
COPY requirements-dev.txt /tmp/requirements-dev.txt
RUN pip3 install --no-cache-dir --break-system-packages -r /tmp/requirements-dev.txt

FROM toolchain AS build
# Unprivileged user: nothing in the build needs root
RUN useradd --create-home builder  && install -d -o builder -g builder /home/builder/project
WORKDIR /home/builder/project
COPY --chown=builder:builder . .
USER builder
RUN cmake --preset core && cmake --build --preset core

FROM build AS test
CMD ["ctest", "--preset", "core"]
