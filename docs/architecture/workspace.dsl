workspace "ESL-project" "C4 model of the nRF52840 HSV Picker firmware" {

    model {
        operator = person "Operator" "Uses the physical button and the USB command interface."

        usbHost = softwareSystem "USB Host" "Computer connected to the device over USB." {
            terminalApp = container "Serial terminal" "Sends CLI commands and displays command responses." "Terminal application"
            logMonitor = container "Log monitor" "Displays diagnostic messages from the USB logging CDC ACM interface." "Serial monitor"
        }

        nrfSdk = softwareSystem "Nordic nRF5 SDK" "External driver and runtime library used by the firmware." {
            sdkServices = container "Drivers and services" "USBD/CDC ACM, logger, GPIOTE, app_timer, clock, PWM and NVMC APIs." "C library"
        }

        firmwareSystem = softwareSystem "HSV Picker firmware" "Single embedded firmware image for nRF52840 / PCA10059." {
            firmware = container "Firmware image" "Bare-metal embedded application; all project modules execute in one image." "C / nRF5 SDK" {

                group "Application" {
                    main = component "main" "Startup coordinator and main event-processing loop." "C"
                    hsvPicker = component "hsv_picker" "User modes, button event handling, color control and persistence policy." "C"
                    pickerState = component "hsv_picker_state" "Loads and schedules persistence of the current HSV value (key 1)." "C"
                    cli = component "hsv_picker_cli" "Receives terminal lines, dispatches commands and formats responses. Compile-time optional." "C" {
                        tags "Optional CLI"
                    }
                    parser = component "command_parser" "Parses CLI command tokens and numeric/name arguments." "C" {
                        tags "Optional CLI"
                    }
                    colors = component "colors_collection" "Maintains up to ten named HSV colors and persists the collection (key 2)." "C" {
                        tags "Optional CLI"
                    }
                }

                group "Input" {
                    button = component "btn" "Classifies confirmed button states as PRESS, RELEASE, SINGLE, DOUBLE and HOLD." "C"
                    buttonHw = component "btn_hw" "Reads BUTTON_1 through GPIOTE and confirms stable state using debounce." "C"
                }

                group "LED control" {
                    ledControl = component "leds_control" "Facade and shared 10 ms update timer for the LED controllers." "C"
                    hsvControl = component "leds_control_hsv" "Calculates the time-dependent HSV component value." "C"
                    yellowControl = component "leds_control_yellow" "Calculates yellow LED OFF/ON and blink patterns." "C"
                    ledsPwm = component "leds_pwm" "Maps yellow/RGB LED values to board PWM channels and caches RGB/HSV." "C"
                    color = component "color" "Validates and converts RGB/HSV values; encodes and decodes HSV payloads." "C"
                    pwm = component "hardware_pwm" "Controls nRF52840 PWM0 and four output channels." "C"
                }

                group "USB" {
                    terminal = component "usb_terminal" "Line-oriented terminal API and input lifecycle." "C"
                    decoder = component "control_decoder" "Decodes text input and terminal key escape sequences." "C"
                    eol = component "eol_detector" "Detects configured line-ending sequences." "C"
                    editor = component "line_editor" "Maintains editable input line, cursor and terminal redraw." "C"
                    history = component "command_history" "Stores and navigates command history." "C"
                    usbPort = component "usb_port" "CDC ACM transport, RX callback and asynchronous TX queue." "C"
                    logger = component "usb_logger" "Initializes Nordic deferred logger and processes USB logging backend." "C"
                }

                group "Persistent storage" {
                    storage = component "flash_storage" "Key-value append-only storage with two-page rotation and RAM index." "C"
                    flashAccess = component "flash_access" "Word read/program and page erase operations through NVMC." "C"
                    layout = component "storage_layout" "Page/record layout, markers, validation and record programming." "C"
                    loader = component "page_loader" "Scans committed records and rebuilds the latest-value index." "C"
                    rotation = component "page_rotation" "Compacts latest values into the inactive page and commits it." "C"
                    state = component "storage_state" "RAM storage state and key index lookup." "C"
                }

                group "Shared services and utilities" {
                    timerService = component "timer_service" "Initializes app_timer after the low-frequency clock is ready." "C"
                    clockService = component "clock_service" "Initializes/reuses the clock driver and holds an LFCLK request." "C"
                    utf8 = component "utf8_support" "Validates UTF-8, performs supported lowercase mapping and cursor navigation." "C"
                }
            }
        }

        operator -> terminalApp "Enters commands and reads CLI responses"
        operator -> firmwareSystem "Uses the physical button"

        firmware -> sdkServices "Uses Nordic SDK drivers and runtime services"
        terminalApp -> firmware "USB CDC ACM command channel"
        firmware -> logMonitor "USB CDC ACM diagnostic log channel"

        main -> logger "usb_logger_init(), usb_logger_process()"
        main -> storage "flash_storage_init()"
        main -> colors "cc_init() when ESTC_USB_CLI_ENABLED=1"
        main -> hsvPicker "hsv_picker_init(), hsv_picker_start(), hsv_picker_process()"
        main -> cli "hsv_picker_cli_init(), hsv_picker_cli_process() when enabled"

        hsvPicker -> timerService "timer_service_init()"
        hsvPicker -> pickerState "picker_state_load(), picker_state_schedule_save(), picker_state_process()"
        hsvPicker -> button "btn_init() and button event callback"
        hsvPicker -> ledControl "lc_init(), lc_set_hsv(), lc_start_hsv_change(), lc_stop_hsv_change()"
        hsvPicker -> logger "log_info(), log_error()"

        pickerState -> storage "flash_storage_read/write(), key 1"
        pickerState -> color "color_hsv_encode/decode(), validation"

        cli -> terminal "usb_terminal_init(), usb_terminal_write()"
        cli -> parser "command_parser_parse()"
        cli -> hsvPicker "hsv_picker_get/set_rgb(), hsv_picker_get/set_hsv()"
        cli -> colors "cc_add/delete/find/get_*()"
        cli -> color "color_get_range(), color_hsv_to_rgb()"
        cli -> logger "log_info()"

        parser -> colors "CC_MAX_NAME_LENGTH"

        colors -> storage "flash_storage_read/write(), key 2"
        colors -> color "RGB/HSV validation, encode/decode"
        colors -> utf8 "UTF-8 validation and lowercase normalization"

        button -> buttonHw "btn_hw_init(), btn_hw_start(); bool pressed callback"
        button -> sdkServices "app_timer_create/start/stop()"
        buttonHw -> sdkServices "nrfx_gpiote_*(), nrf_gpio_pin_read()"
        clockService -> sdkServices "nrf_drv_clock_*()"
        timerService -> sdkServices "app_timer_init()"
        button -> timerService "app_timer framework; HOLD and double-press timers"

        ledControl -> ledsPwm "leds_pwm_init(), set/get color and brightness"
        ledControl -> hsvControl "hsv_init(), hsv_start(), hsv_stop(), hsv_process()"
        ledControl -> yellowControl "yellow_init(), yellow_set_pattern(), yellow_process()"
        ledControl -> timerService "Repeated app_timer, 10 ms"

        hsvControl -> ledsPwm "leds_pwm_get_hsv(), leds_pwm_set_hsv()"
        yellowControl -> ledsPwm "Yellow brightness set/get"
        ledsPwm -> color "RGB/HSV conversion and percent scaling"
        ledsPwm -> pwm "pwm_init(), pwm_set()"
        pwm -> sdkServices "nrfx_pwm_init(), nrfx_pwm_simple_playback()"

        terminal -> usbPort "usb_port_init(), usb_port_process(), usb_port_write()"
        usbPort -> sdkServices "app_usbd_*(), app_usbd_cdc_acm_*()"
        logger -> sdkServices "NRF_LOG_*(), USB logging backend"
        terminal -> decoder "control_decoder_parse()"
        terminal -> eol "eol_detector_init(), eol_detector_process()"
        terminal -> editor "editor_init(), editing and refresh API"
        terminal -> history "history_init(), add and navigation API"
        editor -> utf8 "UTF-8 cursor and character-boundary helpers"

        usbPort -> clockService "clock_service_init() in standalone USB mode without USB logger"

        storage -> flashAccess "Flash word access and page erase"
        flashAccess -> sdkServices "nrfx_nvmc_*()"
        storage -> layout "Page selection and record layout"
        storage -> loader "load_page()"
        storage -> rotation "page_rotate(), compacted size"
        storage -> state "RAM index lookup and state"
        layout -> flashAccess "Read/program markers and payload words"
        loader -> layout "Validate page tail and record layout"
        loader -> state "Rebuild latest-value index"
        rotation -> layout "Write compacted records and page header"
        rotation -> flashAccess "Erase inactive page and write page commit"
        rotation -> state "Update active page and index"
        timerService -> clockService "clock_service_init(); LFCLK dependency"
    }

    views {
        systemContext firmwareSystem "system-context" {
            include *
            autoLayout lr
        }

        container firmwareSystem "containers" {
            include *
            autoLayout lr
        }

        component firmware "firmware-components" {
            include *
            autoLayout lr
        }

        component firmware "application-components" {
            include main hsvPicker pickerState cli parser colors
            autoLayout lr
        }

        component firmware "usb-components" {
            include terminal decoder eol editor history usbPort logger
            autoLayout lr
        }

        component firmware "input-leds-components" {
            include button buttonHw ledControl hsvControl yellowControl ledsPwm color pwm timerService clockService utf8
            autoLayout lr
        }

        component firmware "storage-components" {
            include storage flashAccess layout loader rotation state
            autoLayout lr
        }

        deployment * "Production" {
            deploymentNode "USB host computer" "Operator workstation" "Physical host" {
                containerInstance terminalApp
                containerInstance logMonitor
            }
            deploymentNode "PCA10059" "nRF52840 Dongle board" "Hardware" {
                deploymentNode "nRF52840" "ARM Cortex-M4 MCU" "Microcontroller" {
                    containerInstance firmware
                    infrastructureNode "Internal Flash" "Two 4 KB pages used by flash_storage" "Non-volatile memory"
                    infrastructureNode "PWM0" "Four-channel LED PWM peripheral" "nRF52840 peripheral"
                    infrastructureNode "GPIOTE" "Button edge detection" "nRF52840 peripheral"
                    infrastructureNode "USBD" "USB device controller and CDC ACM endpoints" "nRF52840 peripheral"
                }
            }
            autoLayout lr
        }

        styles {
            element "Person" {
                shape Person
            }
            element "Optional CLI" {
                opacity 70
            }
        }
    }
}
