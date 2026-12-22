if (_BUILDING_FOR_HARDWARE)
    add_executable(TestFlash TestFlash.c)
    target_link_libraries(TestFlash PRIVATE
            EnV5HwConfiguration
            Common
            Spi
            EnV5HwController
            Flash

            Pico::pico_stdlib
            Pico::hardware_spi

            unity
    )
    create_enV5_executable(TestFlash)

    add_executable(TestFreeRTOSTask TestFreeRTOSTask.c)
    target_link_libraries(TestFreeRTOSTask PRIVATE
            Common
            EnV5HwConfiguration
            EnV5HwController
            Gpio
            freeRtosUtils

            freeRtos::FreeRTOS-Kernel
            Pico::hardware_watchdog
            Pico::pico_bootrom
            Pico::pico_stdlib

            unity
    )
    create_enV5_executable(TestFreeRTOSTask)

    add_executable(TestFreeRTOSTaskDualCore TestFreeRTOSTaskDualCore.c)
    target_link_libraries(TestFreeRTOSTaskDualCore PRIVATE
            Common
            EnV5HwConfiguration
            EnV5HwController
            Gpio
            freeRtosUtils

            freeRtos::FreeRTOS-Kernel
            Pico::hardware_watchdog
            Pico::pico_bootrom
            Pico::pico_stdlib

            unity
    )
    create_enV5_executable(TestFreeRTOSTaskDualCore)

    add_executable(TestFreeRTOSQueue TestFreeRTOSQueue.c)
    target_link_libraries(TestFreeRTOSQueue PRIVATE
            Common
            EnV5HwController
            freeRtosUtils

            freeRtos::FreeRTOS-Kernel
            Pico::pico_stdlib
            Pico::pico_bootrom
            Pico::hardware_spi

            unity
    )
    create_enV5_executable(TestFreeRTOSQueue)

    add_executable(TestFilesystem TestFileSystem.c)
    target_link_libraries(TestFilesystem PRIVATE
            Common
            EnV5HwConfiguration
            EnV5HwController
            Esp
            FileSystem
            Flash
            FpgaConfigurationHandler
            Network
            Sleep

            Pico::pico_stdlib
            Pico::pico_bootrom
            Pico::hardware_spi

            unity
    )
    create_enV5_executable(TestFilesystem)

    add_executable(CheckEspForOkViaPico CheckEspForOkViaPico.c)
    target_link_libraries(CheckEspForOkViaPico PRIVATE
            Pico::pico_stdlib
            Pico::hardware_uart
            Pico::hardware_gpio
            unity
    )
    create_enV5_executable(CheckEspForOkViaPico)

    add_executable(TestFPGACommunication TestFPGACommunication.c)
    target_link_libraries(TestFPGACommunication
            Common
            UsbProtocol
            EnV5HwConfiguration
            EnV5HwController
            Flash
            Gpio
            Sleep
            Esp
            Network
            FpgaConfigurationHandler
            Stub

            Pico::pico_stdlib
            Pico::pico_bootrom
            Pico::hardware_spi

            unity
    )
    create_enV5_executable(TestFPGACommunication)

    add_executable(TestAdxl345b TestAdxl345b.c)
    target_link_libraries(TestAdxl345b PRIVATE
            Adxl345b
            Common
            I2c

            Pico::pico_stdlib
            Pico::pico_bootrom
            Pico::hardware_i2c

            unity
    )
    create_enV5_executable(TestAdxl345b)

    add_executable(TestBmi323 TestBmi323.c)
    target_link_libraries(TestBmi323 PRIVATE
            Bmi323
            Common
            EnV5HwConfiguration
            EnV5HwController
            Sleep
            Spi

            Pico::pico_stdlib
            Pico::pico_bootrom
            Pico::hardware_spi

            unity
    )
    create_enV5_executable(TestBmi323)

    add_executable(TestPac193x TestPac193x.c)
    target_link_libraries(TestPac193x PRIVATE
            Common
            EnV5HwConfiguration
            EnV5HwController
            I2c
            Pac193x
            Sleep

            Pico::pico_stdlib
            Pico::pico_bootrom
            Pico::hardware_i2c

            unity
    )
    create_enV5_executable(TestPac193x)
endif ()
