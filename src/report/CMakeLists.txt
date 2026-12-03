sueve_add_module(sueve_report
    SOURCES
        sueve_report_collector.cpp
        sueve_report_environment.cpp
        sueve_report_inventory.cpp
        sueve_report_json_reader.cpp
        sueve_report_json_text.cpp
        sueve_report_json_value.cpp
        sueve_report_results.cpp
        sueve_report_results_output.cpp
        sueve_report_results_reader.cpp
        sueve_report_results_text.cpp
        sueve_report_utf8.cpp
    HEADERS
        ${SUEVE_PRIVATE_INCLUDE_DIR}/report/sueve_report_collector.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/report/sueve_report_environment.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/report/sueve_report_inventory.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/report/sueve_report_json_reader.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/report/sueve_report_json_text.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/report/sueve_report_json_value.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/report/sueve_report_results.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/report/sueve_report_results_output.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/report/sueve_report_results_reader.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/report/sueve_report_results_text.hpp
        ${SUEVE_PRIVATE_INCLUDE_DIR}/report/sueve_report_utf8.hpp)

set_source_files_properties(sueve_report_environment.cpp PROPERTIES
    COMPILE_DEFINITIONS
        "SUEVE_COMPILER_TEXT=\"${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}\"")
