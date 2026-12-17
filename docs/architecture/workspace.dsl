workspace "ESL-project" "C4 model of the nRF52840 HSV Picker firmware" {

    model {
        operator = person "Operator" "Uses the physical button and, when enabled, the USB command line."

        usbHost = softwareSystem "USB host" "A PC or terminal host connected to the device over USB CDC ACM." {
            tags "External"
        }

        firmware = softwareSystem "HSV Picker firmware" "Single embedded firmware image for the nRF52840 Dongle." {
            firmwareImage = container "Firmware image" "The complete application and platform code running on the nRF52840." "C / nRF52840" {

                main = component "Application entry point" "Orders initialization and services CLI, deferred color persistence, and logging in the main loop." "C"
                hsvPicker = component "HSV Picker" "Owns user modes, button-event policy, initial color selection, and the public current-color API." "C"
                pickerState = component "HSV Picker state" "Loads and schedules persistence of the current HSV value." "C"

                button = component "Button event classifier" "Turns confirmed button transitions into press, release, single, double, and hold events." "C"
                buttonHw = component "Button hardware interface" "Handles GPIO/GPIOTE input and debounce." "C"
                timerService = component "Timer service" "Provides application timer setup and shared timer support." "C"
                clockService = component "Clock service" "Provides low-frequency clock initialization for timer operation." "C"

                ledsControl = component "LED control facade" "Coordinates the HSV adjustment and yellow-indicator algorithms on a shared timer." "C"
                hsvControl = component "HSV adjustment controller" "Calculates time-based Hue, Saturation, and Value changes." "C"
                yellowControl = component "Yellow indicator controller" "Generates the mode indication patterns." "C"
                ledsPwm = component "LED PWM abstraction" "Maps RGB and yellow brightness values to board PWM channels and polarity." "C"
                pwm = component "PWM hardware driver" "Configures the nRF52840 PWM peripheral." "C"

                flashStorage = component "Flash Storage" "Provides a key/value API, latest-value index, append, and page rotation." "C"
                usbLogger = component "USB Logger" "Initializes and services the Nordic deferred logging backend over USB CDC ACM." "C"
                usbPort = component "USB Port" "Provides buffered USB CDC ACM byte transport." "C"
                usbTerminal = component "USB Terminal" "Decodes terminal input, edits UTF-8 lines, detects line endings, and keeps command history." "C"

                cli = component "HSV Picker CLI" "Maps completed terminal lines to application and collection operations. Included only when ESTC_USB_CLI_ENABLED=1." "C"
                commandParser = component "Command parser" "Recognizes command names and parses typed arguments." "C"
                colorsCollection = component "Colors collection" "Validates, normalizes, and persists named HSV colors. Included only when ESTC_USB_CLI_ENABLED=1." "C"

                colorUtils = component "Color utilities" "Validates RGB/HSV values and converts between color representations." "C"
                utf8 = component "UTF-8 support" "Validates and lowercases supported UTF-8 names and provides text-boundary helpers." "C"

                main -> usbLogger "Initializes and services"
                main -> flashStorage "Initializes before storage clients"
                main -> colorsCollection "Initializes when CLI is enabled"
                main -> hsvPicker "Initializes and starts"
                main -> cli "Initializes and services when CLI is enabled"

                hsvPicker -> button "Registers the button event handler"
                button -> hsvPicker "Dispatches classified button events"
                hsvPicker -> pickerState "Loads and schedules current HSV"
                hsvPicker -> ledsControl "Sets the current color and starts/stops adjustments"
                hsvPicker -> timerService "Initializes timer support"
                button -> buttonHw "Uses confirmed hardware button state"
                buttonHw -> button "Reports debounced button transitions"
                button -> timerService "Uses app_timer for hold and double-press timing"
                buttonHw -> timerService "Uses app_timer for debounce timing"
                timerService -> clockService "Uses the low-frequency clock"

                ledsControl -> timerService "Runs the shared periodic callback"
                ledsControl -> hsvControl "Updates the selected HSV parameter"
                ledsControl -> yellowControl "Updates the mode indicator"
                hsvControl -> ledsPwm "Applies calculated HSV values"
                yellowControl -> ledsPwm "Applies yellow brightness"
                ledsPwm -> colorUtils "Converts and validates color values"
                ledsPwm -> pwm "Updates physical PWM channels"

                pickerState -> flashStorage "Reads and writes current HSV"
                colorsCollection -> flashStorage "Reads and writes collection key"
                colorsCollection -> colorUtils "Validates and converts saved colors"
                colorsCollection -> utf8 "Validates and normalizes color names"

                cli -> commandParser "Parses each completed command line"
                cli -> usbTerminal "Registers the line callback and writes responses"
                cli -> hsvPicker "Reads, sets, and applies the current color"
                cli -> colorsCollection "Adds, deletes, lists, and finds named colors"
                usbTerminal -> cli "Invokes the completed-line handler"
                usbTerminal -> usbPort "Receives and transmits terminal bytes"
                usbPort -> usbTerminal "Delivers received bytes"
                usbHost -> usbPort "Sends terminal input over USB CDC ACM"
                usbLogger -> usbHost "Sends deferred diagnostic log output"
                usbPort -> usbHost "Transmits terminal data over USB CDC ACM"
            }
        }

        operator -> firmware "Uses the button and observes LED indications"
        operator -> firmwareImage "Interacts with the running firmware"
        operator -> usbHost "Enters CLI commands when the CLI is enabled"
        usbHost -> firmware "Carries CLI input over USB CDC ACM"
        usbHost -> firmwareImage "Exchanges terminal data over USB CDC ACM"
        firmwareImage -> usbHost "Sends terminal responses and diagnostic logs"
    }

    views {
        systemContext firmware "SystemContext" {
            include *
            autoLayout lr
        }

        container firmware "FirmwareContainer" {
            include *
            autoLayout lr
        }

        component firmwareImage "FirmwareComponents" {
            include *
            autoLayout lr
        }

        component firmwareImage "ControlPath" {
            include main hsvPicker button buttonHw timerService clockService
            include ledsControl hsvControl yellowControl ledsPwm pwm colorUtils
            autoLayout lr
        }

        component firmwareImage "CliAndPersistence" {
            include main cli commandParser usbTerminal usbPort usbLogger
            include colorsCollection pickerState flashStorage colorUtils utf8
            autoLayout lr
        }

        dynamic firmwareImage "StartupSequence" {
            main -> usbLogger "Initializes logging"
            main -> flashStorage "Initializes shared Flash Storage"
            main -> colorsCollection "Loads named colors when CLI is enabled"
            main -> hsvPicker "Restores or creates the current HSV state"
            main -> hsvPicker "Starts button processing"
            main -> cli "Initializes the USB CLI when enabled"
            autoLayout lr
        }

        dynamic firmwareImage "ButtonAdjustmentAndSave" {
            buttonHw -> button "Reports a debounced transition"
            button -> hsvPicker "Reports HOLD"
            hsvPicker -> ledsControl "Starts the selected HSV adjustment"
            ledsControl -> hsvControl "Advances the parameter over time"
            hsvControl -> ledsPwm "Applies the calculated HSV value"
            ledsPwm -> pwm "Updates RGB PWM outputs"
            buttonHw -> button "Reports the debounced release"
            button -> hsvPicker "Reports RELEASE"
            hsvPicker -> ledsControl "Stops the adjustment"
            hsvPicker -> pickerState "Queues the final HSV snapshot"
            pickerState -> flashStorage "Writes the snapshot from the main loop"
            autoLayout lr
        }

        dynamic firmwareImage "CliCommandAndPersistence" {
            usbHost -> usbPort "Sends command bytes"
            usbPort -> usbTerminal "Delivers received bytes"
            usbTerminal -> cli "Calls the completed-line handler"
            cli -> commandParser "Parses command and arguments"
            cli -> colorsCollection "Performs named-color operation"
            colorsCollection -> flashStorage "Commits updated collection"
            cli -> hsvPicker "Sets or applies current HSV when requested"
            hsvPicker -> ledsControl "Updates the LED color"
            cli -> usbTerminal "Writes command response"
            usbTerminal -> usbPort "Queues response bytes"
            usbPort -> usbHost "Transmits response over USB"
            autoLayout lr
        }

        styles {
            element "Person" {
                shape person
                background #08427B
                color #FFFFFF
            }
            element "Software System" {
                background #1168BD
                color #FFFFFF
            }
            element "Container" {
                background #438DD5
                color #1D1D1D
            }
            element "Component" {
                background #85BBF0
                color #000000
            }
            element "External" {
                background #999999
                color #1D1D1D
            }
        }
    }
}
