# NVIDIA CUDA Edition build

The NVIDIA edition requests Sherpa-ONNX provider `cuda` and retries CPU if CUDA initialization fails. A CPU-only prebuilt Sherpa package cannot execute CUDA. Build Sherpa-ONNX for Windows x64 with CUDA support following the upstream official guide: https://k2-fsa.github.io/sherpa/onnx/install/windows.html (GPU CUDA 12.x section). Use the same Sherpa version/ABI as the C API header and link library. Install a compatible NVIDIA driver, CUDA toolkit and cuDNN runtime.

The RTX 5050 8GB is the target profile. CUDA execution, VRAM use and speed have not yet been measured on the target PC.
