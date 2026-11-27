cmake_minimum_required(VERSION 3.21)
project(VisionLab VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

if(MSVC)
  add_compile_options(/utf-8 /W3 /permissive-)
  add_compile_definitions(NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets)
find_package(OpenCV REQUIRED)

qt_standard_project_setup()

set(VL_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src")

# ---------------------------------------------------------------------------
# Núcleo de procesamiento (OpenCV puro, sin Qt): reutilizable por la app,
# el autotest y el worker de cámara.
# ---------------------------------------------------------------------------
add_library(visionlab_processing STATIC
    ${VL_SRC}/processing/Common.cpp
    ${VL_SRC}/processing/Filters.cpp
    ${VL_SRC}/processing/Histograms.cpp
    ${VL_SRC}/processing/Threshold.cpp
    ${VL_SRC}/processing/Morphology.cpp
    ${VL_SRC}/processing/Segmentation.cpp
    ${VL_SRC}/processing/Characterization.cpp
    ${VL_SRC}/processing/Calibration.cpp
    ${VL_SRC}/processing/Pipeline.cpp
    ${VL_SRC}/processing/SelfTest.cpp
)
target_include_directories(visionlab_processing PUBLIC
    ${VL_SRC}
    ${OpenCV_INCLUDE_DIRS}
)
target_link_libraries(visionlab_processing PUBLIC ${OpenCV_LIBS})

# ---------------------------------------------------------------------------
# Aplicación Qt
# ---------------------------------------------------------------------------
qt_add_executable(VisionLab WIN32
    ${VL_SRC}/main.cpp
    ${VL_SRC}/app/MainWindow.h
    ${VL_SRC}/app/MainWindow.cpp
    ${VL_SRC}/app/ImageView.h
    ${VL_SRC}/app/ImageView.cpp
    ${VL_SRC}/app/ParamPanel.h
    ${VL_SRC}/app/ParamPanel.cpp
    ${VL_SRC}/app/OperationCatalog.h
    ${VL_SRC}/app/OperationCatalog.cpp
    ${VL_SRC}/app/FrameUtils.h
    ${VL_SRC}/app/FrameUtils.cpp
    ${VL_SRC}/app/LiveWorker.h
    ${VL_SRC}/app/LiveWorker.cpp
    ${VL_SRC}/Processing.h
)
target_include_directories(VisionLab PRIVATE ${VL_SRC})
target_link_libraries(VisionLab PRIVATE Qt6::Widgets visionlab_processing)

# ---------------------------------------------------------------------------
# Autocomprobación de consola
# ---------------------------------------------------------------------------
add_executable(selftest tests/selftest.cpp)
target_link_libraries(selftest PRIVATE visionlab_processing)

enable_testing()
add_test(NAME selftest COMMAND selftest
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

# ---------------------------------------------------------------------------
# Despliegue de DLLs en Windows (junto al .exe)
# ---------------------------------------------------------------------------
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/DeployOpenCV.cmake)

vl_deploy_opencv(VisionLab)
vl_deploy_opencv(selftest)

if(WIN32)
  if(TARGET Qt6::windeployqt)
    add_custom_command(TARGET VisionLab POST_BUILD
      COMMAND Qt6::windeployqt
        --no-translations
        --no-compiler-runtime
        "$<TARGET_FILE:VisionLab>"
      COMMENT "Desplegando Qt con windeployqt"
    )
  else()
    message(WARNING "Qt6::windeployqt no está disponible; ejecuta windeployqt manualmente.")
  endif()
endif()

# ---------------------------------------------------------------------------
# Instalación (opcional)
# ---------------------------------------------------------------------------
include(GNUInstallDirs)
install(TARGETS VisionLab RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(TARGETS selftest RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
