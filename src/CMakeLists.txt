set(EXECUTABLE_OUTPUT_PATH ..)

add_library(bcc_lib driver.c lexer.c parser.c
        arena.c ir_gen.c pretty_print.c
        codegen.c
        semantic_analysis.c
        types.h
)

add_executable(bcc main.c)
target_link_libraries(bcc PRIVATE bcc_lib)

add_executable(semantic_analysis_test semantic_analysis_test.c)
target_link_libraries(semantic_analysis_test PRIVATE bcc_lib)

add_test(NAME SemanticAnalysisTest COMMAND semantic_analysis_test)