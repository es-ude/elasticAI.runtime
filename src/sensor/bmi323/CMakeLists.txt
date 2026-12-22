include(FetchContent)

FetchContent_Declare(
  bmi323
  GIT_REPOSITORY https://github.com/boschsensortec/BMI323_SensorAPI.git
  GIT_TAG v2.1.0)
FetchContent_MakeAvailable(bmi323)

add_library(external_bmi323_bosch_lib "${bmi323_SOURCE_DIR}/bmi3.c"
                                      "${bmi323_SOURCE_DIR}/bmi323.c")

target_include_directories(external_bmi323_bosch_lib
                           PUBLIC "${bmi323_SOURCE_DIR}")

add_library(Bmi323 Bmi323.c)
target_include_directories(Bmi323 PUBLIC include)
target_link_libraries(Bmi323
  PUBLIC external_bmi323_bosch_lib
  PRIVATE Common Sleep Spi)

if(_BUILDING_FOR_HARDWARE)
  target_link_libraries(Bmi323 PRIVATE Pico::pico_stdlib)
else()
  target_link_libraries(Bmi323 PRIVATE m)
endif()
