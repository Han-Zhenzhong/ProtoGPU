cmake_minimum_required(VERSION 3.20)

project(gpu_sim LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Python3 COMPONENTS Interpreter REQUIRED)

set(GPUSIM_PTX2IR_FRAGMENT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/ptx2ir/fragments")
set(GPUSIM_IR2UOP_FRAGMENT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/assets/ir2uop/fragments")
set(GPUSIM_PTX2IR_GENERATED_JSON "${CMAKE_CURRENT_SOURCE_DIR}/assets/ptx2ir/ptx64_ir_maps.generated.json")
set(GPUSIM_IR2UOP_GENERATED_JSON "${CMAKE_CURRENT_SOURCE_DIR}/assets/ir2uop/ir_uop_maps.generated.json")
set(GPUSIM_ASSET_MERGE_REPORT "${CMAKE_CURRENT_BINARY_DIR}/generated/asset_merge/asset_merge_report.json")

file(GLOB_RECURSE GPUSIM_PTX2IR_FRAGMENT_FILES CONFIGURE_DEPENDS
  "${GPUSIM_PTX2IR_FRAGMENT_DIR}/*.json"
)
file(GLOB_RECURSE GPUSIM_IR2UOP_FRAGMENT_FILES CONFIGURE_DEPENDS
  "${GPUSIM_IR2UOP_FRAGMENT_DIR}/*.json"
)

add_custom_command(
  OUTPUT
    ${GPUSIM_PTX2IR_GENERATED_JSON}
    ${GPUSIM_IR2UOP_GENERATED_JSON}
    ${GPUSIM_ASSET_MERGE_REPORT}
  COMMAND ${Python3_EXECUTABLE}
          ${CMAKE_CURRENT_SOURCE_DIR}/tools/generators/merge_instruction_assets.py
          merge
          --ptx-fragments-dir ${GPUSIM_PTX2IR_FRAGMENT_DIR}
          --desc-fragments-dir ${GPUSIM_IR2UOP_FRAGMENT_DIR}
          --ptx-schema ${CMAKE_CURRENT_SOURCE_DIR}/schemas/ptx_isa.schema.json
          --desc-schema ${CMAKE_CURRENT_SOURCE_DIR}/schemas/inst_desc.schema.json
          --ptx-output ${GPUSIM_PTX2IR_GENERATED_JSON}
          --desc-output ${GPUSIM_IR2UOP_GENERATED_JSON}
          --report-output ${GPUSIM_ASSET_MERGE_REPORT}
  DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/tools/generators/merge_instruction_assets.py
    ${CMAKE_CURRENT_SOURCE_DIR}/schemas/ptx_isa.schema.json
    ${CMAKE_CURRENT_SOURCE_DIR}/schemas/inst_desc.schema.json
    ${GPUSIM_PTX2IR_FRAGMENT_FILES}
    ${GPUSIM_IR2UOP_FRAGMENT_FILES}
  VERBATIM
)

add_custom_target(gpusim-merge-instruction-assets
  DEPENDS
    ${GPUSIM_PTX2IR_GENERATED_JSON}
    ${GPUSIM_IR2UOP_GENERATED_JSON}
    ${GPUSIM_ASSET_MERGE_REPORT}
)

add_library(gpusim_core
  src/common/json.cpp
  src/common/contracts.cpp
  src/observability/observability.cpp
  src/instruction/descriptor_registry.cpp
  src/instruction/uop_registry.cpp
  src/instruction/families/shfl/shfl_validator.cpp
  src/instruction/families/shfl/shfl_handler.cpp
  src/instruction/families/shfl/shfl_register.cpp
  src/instruction/ptx_isa.cpp
  src/instruction/expander.cpp
  src/frontend/parser.cpp
  src/frontend/binder.cpp
  src/memory/memory.cpp
  src/units/exec_core.cpp
  src/units/control_unit.cpp
  src/units/mem_unit.cpp
  src/simt/control_flow_analysis.cpp
  src/simt/simt.cpp
  src/runtime/deps.cpp
  src/runtime/cta_scheduler.cpp
  src/runtime/engines.cpp
  src/runtime/runtime.cpp
  src/runtime/workload.cpp
  src/simt/warp_scheduler.cpp
)

add_dependencies(gpusim_core gpusim-merge-instruction-assets)

# gpusim_core is linked into shared libraries (e.g. the CUDA runtime shim),
# so it must be built as position-independent code on ELF platforms.
set_target_properties(gpusim_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_include_directories(gpusim_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_definitions(gpusim_core PRIVATE
  GPUSIM_VERSION="0.1"
)

add_executable(gpu-sim-cli
  src/apps/cli/main.cpp
)

target_link_libraries(gpu-sim-cli PRIVATE gpusim_core)

# --- CUDA Runtime Shim (MVP) ---
# A minimal libcudart replacement that routes selected CUDA Runtime APIs to gpu-sim.
set(GPUSIM_CUDART_SHIM_GEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/generated/cudart_shim")
set(GPUSIM_CUDART_SHIM_EMBED_CPP "${GPUSIM_CUDART_SHIM_GEN_DIR}/assets_embedded.cpp")

add_custom_command(
  OUTPUT ${GPUSIM_CUDART_SHIM_EMBED_CPP}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${GPUSIM_CUDART_SHIM_GEN_DIR}
  COMMAND ${CMAKE_COMMAND}
          -DOUT=${GPUSIM_CUDART_SHIM_EMBED_CPP}
          -DCONFIG_JSON=${CMAKE_CURRENT_SOURCE_DIR}/assets/sim_configs/sim_simple_config.json
          -DPTX_ISA_JSON=${GPUSIM_PTX2IR_GENERATED_JSON}
          -DINST_DESC_JSON=${GPUSIM_IR2UOP_GENERATED_JSON}
          -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/generate_cudart_shim_assets.cmake
  DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/generate_cudart_shim_assets.cmake
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/sim_configs/sim_simple_config.json
    ${GPUSIM_PTX2IR_GENERATED_JSON}
    ${GPUSIM_IR2UOP_GENERATED_JSON}
  VERBATIM
)

add_library(cudart-shim SHARED
  ${GPUSIM_CUDART_SHIM_EMBED_CPP}
  cuda/src/cudart_shim/exports.cpp
  cuda/src/cudart_shim/assets/assets_provider.cpp
  cuda/src/cudart_shim/kernel/fatbin_registry.cpp
  cuda/src/cudart_shim/kernel/kernel_args_pack.cpp
  cuda/src/cudart_shim/kernel/kernel_registry.cpp
  cuda/src/cudart_shim/kernel/launch_config_stack.cpp
  cuda/src/cudart_shim/kernel/ptx_entry_validate.cpp
  cuda/src/cudart_shim/memory/device_memory.cpp
  cuda/src/cudart_shim/runtime/error_state.cpp
  cuda/src/cudart_shim/runtime/runtime_context.cpp
  cuda/src/cudart_shim/streams/stream_scheduler.cpp
)

target_include_directories(cudart-shim PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/include
  ${CMAKE_CURRENT_SOURCE_DIR}/cuda/src
  ${GPUSIM_CUDART_SHIM_GEN_DIR}
)

target_link_libraries(cudart-shim PRIVATE gpusim_core)
target_compile_definitions(cudart-shim PRIVATE GPUSIM_CUDART_SHIM_BUILD)

# Match the loader name expected by Linux demo binaries: libcudart.so.12
set_target_properties(cudart-shim PROPERTIES
  OUTPUT_NAME "cudart"
  SOVERSION 12
  VERSION 12.0
)

# Provide ELF symbol versions expected by some clang/NVIDIA-linked demo binaries.
if (UNIX AND NOT APPLE)
  set(GPUSIM_CUDART_VERSION_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/cuda/src/cudart_shim/libcudart.so.12.map")
  target_link_options(cudart-shim PRIVATE
    "-Wl,--version-script=${GPUSIM_CUDART_VERSION_SCRIPT}"
  )
  set_property(TARGET cudart-shim APPEND PROPERTY LINK_DEPENDS "${GPUSIM_CUDART_VERSION_SCRIPT}")
endif()

include(CTest)
if (BUILD_TESTING)
  # GPU sim unit tests: core parser / ISA mapping / semantic execution coverage.
  add_test(
    NAME gpu-sim-asset-merge-validate
    COMMAND ${Python3_EXECUTABLE}
            ${CMAKE_CURRENT_SOURCE_DIR}/tools/generators/merge_instruction_assets.py
            validate
            --ptx-fragments-dir ${GPUSIM_PTX2IR_FRAGMENT_DIR}
            --desc-fragments-dir ${GPUSIM_IR2UOP_FRAGMENT_DIR}
            --ptx-schema ${CMAKE_CURRENT_SOURCE_DIR}/schemas/ptx_isa.schema.json
            --desc-schema ${CMAKE_CURRENT_SOURCE_DIR}/schemas/inst_desc.schema.json
  )

  add_executable(gpu-sim-tests
    tests/unit/ptx_isa_mapper_tests.cpp
  )
  target_link_libraries(gpu-sim-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-tests COMMAND gpu-sim-tests)

  # CUDA shim unit tests: host-side shim ABI / override / streaming API coverage.
  add_executable(cudart-shim-smoke-tests
    tests/cuda/cudart_shim_memory_smoke_tests.cpp
  )
  target_include_directories(cudart-shim-smoke-tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/cuda/src
  )
  target_link_libraries(cudart-shim-smoke-tests PRIVATE cudart-shim)
  add_test(NAME cudart-shim-smoke-tests COMMAND cudart-shim-smoke-tests)

  add_executable(cudart-shim-ptx-override-tests
    cuda/src/cudart_shim/kernel/fatbin_registry.cpp
    cuda/src/cudart_shim/kernel/ptx_entry_validate.cpp
    tests/cuda/cudart_shim_ptx_override_tests.cpp
  )
  target_include_directories(cudart-shim-ptx-override-tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/cuda/src
  )
  add_test(NAME cudart-shim-ptx-override-tests COMMAND cudart-shim-ptx-override-tests)

  # Streaming shim test (no CUDA toolkit required): exercises cudaStream* + cudaMemcpyAsync.
  add_executable(cudart-shim-streaming-tests
    tests/cuda/cudart_shim_streaming_tests.cpp
  )
  target_include_directories(cudart-shim-streaming-tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/cuda/src
  )
  target_link_libraries(cudart-shim-streaming-tests PRIVATE cudart-shim)
  add_test(
    NAME cudart-shim-streaming-tests
    COMMAND ${CMAKE_COMMAND} -E env
            LD_LIBRARY_PATH=$<TARGET_FILE_DIR:cudart-shim>
            $<TARGET_FILE:cudart-shim-streaming-tests>
  )
  set_tests_properties(cudart-shim-streaming-tests PROPERTIES
    PASS_REGULAR_EXPRESSION "OK"
  )

  # CUDA shim integration tests: end-to-end demo execution through the shim.
  # Compile .cu sources when the CUDA toolchain is available; otherwise fall back
  # to the prebuilt demo binary/PTX artifacts. Linux/WSL only.
  if (UNIX AND NOT APPLE)
    add_test(
      NAME cudart-shim-demo-integration
      COMMAND ${CMAKE_COMMAND} -E env
              GPUSIM_TEST_SKIP_RC=125
              GPUSIM_CUDART_SHIM_LOG=0
              CONFIG=$<CONFIG>
                  bash ${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_cuda_shim_e2e_demo_integration.sh
                   ${CMAKE_BINARY_DIR}
    )
    set_tests_properties(cudart-shim-demo-integration PROPERTIES
      PASS_REGULAR_EXPRESSION "OK"
      SKIP_RETURN_CODE 125
    )

    add_test(
      NAME cudart-shim-multi-ptx-demo-integration
      COMMAND ${CMAKE_COMMAND} -E env
              GPUSIM_TEST_SKIP_RC=125
              GPUSIM_CUDART_SHIM_LOG=0
              CONFIG=$<CONFIG>
                  bash ${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_cuda_shim_e2e_multi_ptx_demo_integration.sh
                   ${CMAKE_BINARY_DIR}
    )
    set_tests_properties(cudart-shim-multi-ptx-demo-integration PROPERTIES
      PASS_REGULAR_EXPRESSION "OK"
      SKIP_RETURN_CODE 125
    )

    add_test(
      NAME cudart-shim-warp-reduce-add-demo-integration
      COMMAND ${CMAKE_COMMAND} -E env
              GPUSIM_TEST_SKIP_RC=125
              GPUSIM_CUDART_SHIM_LOG=0
              CONFIG=$<CONFIG>
                  bash ${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_cuda_shim_e2e_warp_reduce_add_demo_cu.sh
                   ${CMAKE_BINARY_DIR}
    )
    set_tests_properties(cudart-shim-warp-reduce-add-demo-integration PROPERTIES
      PASS_REGULAR_EXPRESSION "OK"
      SKIP_RETURN_CODE 125
    )

    add_test(
      NAME cudart-shim-streaming-demo-integration
      COMMAND ${CMAKE_COMMAND} -E env
              GPUSIM_TEST_SKIP_RC=125
              GPUSIM_CUDART_SHIM_LOG=0
              CONFIG=$<CONFIG>
                  bash ${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_cuda_shim_e2e_streaming_demo_cu.sh
                   ${CMAKE_BINARY_DIR}
    )
    set_tests_properties(cudart-shim-streaming-demo-integration PROPERTIES
      PASS_REGULAR_EXPRESSION "OK"
      SKIP_RETURN_CODE 125
    )
  endif()

  # GPU sim unit tests: instruction descriptors, SIMT, memory, observability,
  # public APIs, builtins, and config parsing.
  add_executable(gpu-sim-inst-desc-tests
    tests/unit/inst_desc_registry_tests.cpp
  )
  target_link_libraries(gpu-sim-inst-desc-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-inst-desc-tests COMMAND gpu-sim-inst-desc-tests)

  add_executable(gpu-sim-simt-tests
    tests/unit/simt_predication_controlflow_tests.cpp
  )
  target_link_libraries(gpu-sim-simt-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-simt-tests COMMAND gpu-sim-simt-tests)

  add_executable(gpu-sim-memory-tests
    tests/unit/memory_no_cache_addrspace_tests.cpp
  )
  target_link_libraries(gpu-sim-memory-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-memory-tests COMMAND gpu-sim-memory-tests)

  add_executable(gpu-sim-observability-contract-tests
    tests/unit/observability_output_contract_tests.cpp
  )
  target_link_libraries(gpu-sim-observability-contract-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-observability-contract-tests COMMAND gpu-sim-observability-contract-tests)

  add_executable(gpu-sim-public-api-tests
    tests/unit/public_api_in_memory_tests.cpp
  )
  target_link_libraries(gpu-sim-public-api-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-public-api-tests COMMAND gpu-sim-public-api-tests)

  add_executable(gpu-sim-builtins-tests
    tests/unit/builtins_tests.cpp
  )
  target_link_libraries(gpu-sim-builtins-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-builtins-tests COMMAND gpu-sim-builtins-tests)

  add_executable(gpu-sim-config-parse-tests
    tests/unit/config_parse_tests.cpp
  )
  target_link_libraries(gpu-sim-config-parse-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-config-parse-tests COMMAND gpu-sim-config-parse-tests)

  add_executable(gpu-sim-uop-registry-tests
    tests/unit/uop_registry_tests.cpp
  )
  target_link_libraries(gpu-sim-uop-registry-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-uop-registry-tests COMMAND gpu-sim-uop-registry-tests)

  add_executable(gpu-sim-uop-dispatch-bridge-tests
    tests/unit/uop_dispatch_bridge_tests.cpp
  )
  target_link_libraries(gpu-sim-uop-dispatch-bridge-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-uop-dispatch-bridge-tests COMMAND gpu-sim-uop-dispatch-bridge-tests)

  add_executable(gpu-sim-descriptor-resolution-tests
    tests/unit/descriptor_resolution_tests.cpp
  )
  target_link_libraries(gpu-sim-descriptor-resolution-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-descriptor-resolution-tests COMMAND gpu-sim-descriptor-resolution-tests)

  add_executable(gpu-sim-operand-parser-tests
    tests/unit/operand_parser_tests.cpp
  )
  target_link_libraries(gpu-sim-operand-parser-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-operand-parser-tests COMMAND gpu-sim-operand-parser-tests)

  add_executable(gpu-sim-dual-representation-tests
    tests/unit/dual_representation_tests.cpp
  )
  target_link_libraries(gpu-sim-dual-representation-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-dual-representation-tests COMMAND gpu-sim-dual-representation-tests)

  add_executable(gpu-sim-shfl-validator-tests
    tests/unit/instruction_families/shfl_validator_tests.cpp
  )
  target_link_libraries(gpu-sim-shfl-validator-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-shfl-validator-tests COMMAND gpu-sim-shfl-validator-tests)

  add_executable(gpu-sim-shfl-handler-tests
    tests/unit/instruction_families/shfl_handler_tests.cpp
  )
  target_link_libraries(gpu-sim-shfl-handler-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-shfl-handler-tests COMMAND gpu-sim-shfl-handler-tests)

  add_executable(gpu-sim-shfl-differential-tests
    tests/unit/instruction_families/shfl_differential_tests.cpp
  )
  target_link_libraries(gpu-sim-shfl-differential-tests PRIVATE gpusim_core)
  add_test(NAME gpu-sim-shfl-differential-tests COMMAND gpu-sim-shfl-differential-tests)

  # GPU sim Tier-0 regression: end-to-end semantic bring-up coverage.
  add_executable(gpu-sim-tiny-gpt2-mincov-tests
    tests/tiny_gpt2_minimal_coverage_tests.cpp
  )
  target_link_libraries(gpu-sim-tiny-gpt2-mincov-tests PRIVATE gpusim_core)
  add_test(
    NAME gpu-sim-tiny-gpt2-mincov-tests
    COMMAND ${CMAKE_COMMAND} -E chdir ${CMAKE_CURRENT_SOURCE_DIR}
            $<TARGET_FILE:gpu-sim-tiny-gpt2-mincov-tests>
  )

  # GPU sim integration tests: CLI workload smoke coverage across launch/runtime IO paths.
  add_test(
    NAME gpu-sim-workload-smoke-single-stream
    COMMAND ${CMAKE_COMMAND} -E chdir ${CMAKE_CURRENT_SOURCE_DIR}
            $<TARGET_FILE:gpu-sim-cli>
            --config assets/sim_configs/sim_simple_config.json
            --workload assets/workloads/smoke_single_stream.json
            --trace out/workload_smoke_single_stream.trace.jsonl
            --stats out/workload_smoke_single_stream.stats.json
  )

  add_test(
    NAME gpu-sim-workload-smoke-two-stream-event
    COMMAND ${CMAKE_COMMAND} -E chdir ${CMAKE_CURRENT_SOURCE_DIR}
            $<TARGET_FILE:gpu-sim-cli>
            --config assets/sim_configs/sim_simple_config.json
            --workload assets/workloads/smoke_two_stream_event.json
            --trace out/workload_smoke_two_stream_event.trace.jsonl
            --stats out/workload_smoke_two_stream_event.stats.json
  )
endif()
