cmake_minimum_required(VERSION 3.15)
project(TavernZeratoGuess)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置 MSVC 使用 UTF-8 编码
if(MSVC)
    add_compile_options(/utf-8)
endif()

# ImGui 源文件
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/imgui)
set(IMGUI_SOURCES
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_demo.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
    ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
)

# 主程序源文件
set(SOURCES
    src/main.cpp
    src/card_logic.cpp
    src/card_loader.cpp
    src/overlay_window.cpp
    src/screen_capture.cpp
    src/card_recognizer.cpp
    src/game_detector.cpp
    src/recognition_client.cpp
    src/logger.cpp
)

add_executable(${PROJECT_NAME} WIN32 ${SOURCES} ${IMGUI_SOURCES})

# 包含目录
target_include_directories(${PROJECT_NAME} PRIVATE
    ${IMGUI_DIR}
    ${IMGUI_DIR}/backends
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${CMAKE_CURRENT_SOURCE_DIR}/3rdparty/json/include
)

# Windows 链接库
target_link_libraries(${PROJECT_NAME} 
    d3d11.lib
    dxgi.lib
    d3dcompiler.lib
    gdiplus.lib
    winhttp.lib
)

# 设置输出目录
set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# 复制数据文件到输出目录
set(DATA_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/ref/SCTavernVoidSeekerPublic/data)
set(DATA_DEST_DIR ${CMAKE_BINARY_DIR}/bin/$<CONFIG>/data)

# 添加自定义命令：构建后复制数据文件
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory ${DATA_DEST_DIR}
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DATA_SOURCE_DIR}/core.json ${DATA_DEST_DIR}/core.json
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DATA_SOURCE_DIR}/pack1JunBeiJingSai.json ${DATA_DEST_DIR}/pack1JunBeiJingSai.json
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DATA_SOURCE_DIR}/pack2ZuoZhanJiHua.json ${DATA_DEST_DIR}/pack2ZuoZhanJiHua.json
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DATA_SOURCE_DIR}/pack3JuanTuChongLai.json ${DATA_DEST_DIR}/pack3JuanTuChongLai.json
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DATA_SOURCE_DIR}/pack4ShiBuWoDai.json ${DATA_DEST_DIR}/pack4ShiBuWoDai.json
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DATA_SOURCE_DIR}/pack5ChongZhuangShangZhen.json ${DATA_DEST_DIR}/pack5ChongZhuangShangZhen.json
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DATA_SOURCE_DIR}/pack6QiongBingDuWu.json ${DATA_DEST_DIR}/pack6QiongBingDuWu.json
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${DATA_SOURCE_DIR}/pack7YiNianZhiCha.json ${DATA_DEST_DIR}/pack7YiNianZhiCha.json
    COMMENT "Copying card data files to output directory..."
)

