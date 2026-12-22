add_library(SpiDummy Spi.c)
target_include_directories(SpiDummy PUBLIC include)
target_link_libraries(SpiDummy PUBLIC Spi)
