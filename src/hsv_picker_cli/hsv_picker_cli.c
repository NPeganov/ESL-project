#include <stdbool.h>

#include "app_usbd.h"
#include "app_usbd_cdc_acm.h"
#include "nrf_cli.h"
#include "nrf_cli_cdc_acm.h"

#include "hsv_picker_cli.h"

#define CLI_LOG_QUEUE_SIZE 4

NRF_CLI_CDC_ACM_DEF(m_cli_cdc_acm_transport);

NRF_CLI_DEF(m_cli,
            "hsv:~$ ",
            &m_cli_cdc_acm_transport.transport,
            '\r',
            CLI_LOG_QUEUE_SIZE);

// Initialize the Nordic CLI and register its CDC ACM class.
bool hsv_picker_cli_init(void) {
    ret_code_t ret = nrf_cli_init(&m_cli, NULL, false, false, NRF_LOG_SEVERITY_INFO);
    if (ret != NRF_SUCCESS) return false;

    app_usbd_class_inst_t const * class_cdc_acm =
        app_usbd_cdc_acm_class_inst_get(&nrf_cli_cdc_acm);

    ret = app_usbd_class_append(class_cdc_acm);
    return ret == NRF_SUCCESS;
}

// Start the CLI after the USB classes have been registered.
bool hsv_picker_cli_start(void) {
    return nrf_cli_start(&m_cli) == NRF_SUCCESS;
}

// Process pending CLI input and output.
void hsv_picker_cli_process(void) {
    nrf_cli_process(&m_cli);
}
