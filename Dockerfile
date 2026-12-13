# Stage 1: build the tool and run the tests
FROM ubuntu:24.04 AS build
RUN apt-get update \
 && apt-get install -y --no-install-recommends g++ cmake ninja-build \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /src
COPY CMakeLists.txt ./
COPY src/core src/core
COPY tools/ve_scene_tool.cpp tools/
COPY config config
COPY tests tests
RUN cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release \
      -DVE_BUILD_APP=OFF -DVE_BUILD_TESTS=ON -DVE_BUILD_TOOLS=ON \
 && cmake --build build \
 && ctest --test-dir build --output-on-failure

# Stage 2: final image without compiler and sources
FROM ubuntu:24.04 AS runtime
RUN useradd --system --no-create-home --uid 10001 appuser
COPY --from=build /src/build/ve_scene_tool /usr/local/bin/ve_scene_tool
USER appuser
WORKDIR /data
ENV VE_OUTPUT_FORMAT=json
ENTRYPOINT ["ve_scene_tool"]
CMD ["--help"]
