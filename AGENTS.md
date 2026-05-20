# Repository Guidelines

## Project Structure & Module Organization
All runtime sources live in `cpp/`. `main.cc`, `postprocess.*`, and `rknpu2/yolov5.cc` orchestrate capture, inference, and RKNN bindings. Support libraries (DMA, file, drawing, font) compile from `cpp/utils/`, while vendored code (allocator, OpenCV, librga, stb, rk* libs) sits in `cpp/3rdparty/`. Models, label lists, anchors, and test media stay in `model/`; installs mirror them into `install/<repo>/model/` for target copies.

## Build, Test, and Development Commands
Cross-compiling assumes the RK3588 Buildroot toolchain under `/opt/atk-dlrk3588-toolchain`. From `cpp/`, run `./build-linux.sh` to export `CC/CXX`, configure CMake, build with `make -j4`, and stage binaries plus `.rknn` assets into `install/<repo-name>/`. For manual iterations use:
```
cd cpp
cmake -B build/rk3588 -S . -DCMAKE_INSTALL_PREFIX=install/yolov5 -DCMAKE_BUILD_TYPE=Release
cmake --build build/rk3588 -j4
cmake --build build/rk3588 --target install
```
Launch inference via `install/yolov5/rknn_yolov5_cam install/yolov5/model/best1.rknn main` (or `sub`) and sanity-check DMA/RGA paths with `install/yolov5/rga_test`.

## Coding Style & Naming Conventions
Adopt C++11, four-space indentation, braces on new lines, and snake_case for functions, variables, and filenames. Keep macros uppercase with concise prefixes, and favor STL utilities already used in `main.cc`. Keep pipeline strings readable, and gate board-specific knobs behind variables or `#define`s. Format touched `.cc`/`.h` files with `clang-format -style=LLVM` before publishing.

## Testing Guidelines
Testing is manual on RK3588 hardware. Run `rknn_yolov5_cam` twice: once against the bundled credentials/streams and once on your stream, logging FPS plus CPU/RGA load (available via `/proc/rga/rga_busy` or `rga_test`). When tuning thresholds update `BOX_THRESH`/`NMS_THRESH` consistently and document expected detections with screenshots or saved frames.

## Commit & Pull Request Guidelines
Even though this export lacks `.git`, upstream RKNN demos favor short imperative Conventional-Commit subjects such as `fix(postprocess): guard bbox count`. Keep subjects <=72 characters, add context (board, SDK, model) in the body, and reference any ticket or upstream diff. Pull requests should outline purpose, build/test commands, datasets or models touched, and include detection screenshots or latency/throughput tables.

## Security & Configuration Tips
Do not commit RTSP credentials or licensed `.rknn` binaries; inject secrets through environment variables (`RTSP_USER`, `RTSP_PASS`) and keep them out of scripts. Verify `/opt/atk-dlrk3588-toolchain` is accessible before builds; if you relocate it, override `TOOLCHAIN_DIR`/`GCC_COMPILER` locally rather than editing committed defaults, and mention custom paths plus dependency hashes in review notes.
