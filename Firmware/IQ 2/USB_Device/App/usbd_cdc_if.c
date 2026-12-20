/* USER CODE BEGIN Header */
/**
 ******************************************************************************
 * @file           : usbd_cdc_if.c
 * @version        : v3.0_Cube
 * @brief          : Usb device for Virtual Com Port.
 ******************************************************************************
 * @attention
 *
 * Copyright (c) 2026 STMicroelectronics.
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 *
 ******************************************************************************
 */
/* USER CODE END Header */

/* Includes ------------------------------------------------------------------*/
#include "usbd_cdc_if.h"

/* USER CODE BEGIN INCLUDE */
extern DAC_HandleTypeDef hdac1;
/* USER CODE END INCLUDE */

/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/

/* USER CODE BEGIN PV */
/* Private variables ---------------------------------------------------------*/
extern uint32_t dmaBuf[];
extern volatile uint16_t wr;
extern volatile uint8_t rx_stalled;
uint16_t free_pairs(void);
static uint8_t carry, have_carry = 0;

/* Command frame: [type][type][A][B]  ->  cmd_word = (A << 8) | B
 * type 0x80 = set frequency (0.1 MHz units), 0xF0 = set attenuation (dB) */
volatile uint16_t freq_word = 0, att_word = 0;
volatile uint8_t freq_req = 0, att_req = 0;
static uint8_t cmd_type, cmd_state = 0, cmd_hi;
/* USER CODE END PV */

/** @addtogroup STM32_USB_OTG_DEVICE_LIBRARY
 * @brief Usb device library.
 * @{
 */

/** @addtogroup USBD_CDC_IF
 * @{
 */

/* USER CODE BEGIN PRIVATE_TYPES */

/* USER CODE END PRIVATE_TYPES */

/* USER CODE BEGIN PRIVATE_DEFINES */
/* USER CODE END PRIVATE_DEFINES */

/* USER CODE BEGIN PRIVATE_MACRO */

/* USER CODE END PRIVATE_MACRO */

/** Received data over USB are stored in this buffer      */
uint8_t UserRxBufferFS[APP_RX_DATA_SIZE];

/** Data to send over USB CDC are stored in this buffer   */
uint8_t UserTxBufferFS[APP_TX_DATA_SIZE];

/* USER CODE BEGIN PRIVATE_VARIABLES */

/* USER CODE END PRIVATE_VARIABLES */

extern USBD_HandleTypeDef hUsbDeviceFS;

/* USER CODE BEGIN EXPORTED_VARIABLES */

/* USER CODE END EXPORTED_VARIABLES */

static int8_t CDC_Init_FS(void);
static int8_t CDC_DeInit_FS(void);
static int8_t CDC_Control_FS(uint8_t cmd, uint8_t *pbuf, uint16_t length);
static int8_t CDC_Receive_FS(uint8_t *pbuf, uint32_t *Len);
static int8_t CDC_TransmitCplt_FS(uint8_t *pbuf, uint32_t *Len, uint8_t epnum);

/* USER CODE BEGIN PRIVATE_FUNCTIONS_DECLARATION */

/* USER CODE END PRIVATE_FUNCTIONS_DECLARATION */

USBD_CDC_ItfTypeDef USBD_Interface_fops_FS = { CDC_Init_FS, CDC_DeInit_FS,
		CDC_Control_FS, CDC_Receive_FS, CDC_TransmitCplt_FS };

/* Private functions ---------------------------------------------------------*/
static int8_t CDC_Init_FS(void) {
	/* USER CODE BEGIN 3 */
	/* Set Application Buffers */
	USBD_CDC_SetTxBuffer(&hUsbDeviceFS, UserTxBufferFS, 0);
	USBD_CDC_SetRxBuffer(&hUsbDeviceFS, UserRxBufferFS);
	USBD_CDC_ReceivePacket(&hUsbDeviceFS);
	return (USBD_OK);
	/* USER CODE END 3 */
}

static int8_t CDC_DeInit_FS(void) {
	/* USER CODE BEGIN 4 */
	return (USBD_OK);
	/* USER CODE END 4 */
}

static int8_t CDC_Control_FS(uint8_t cmd, uint8_t *pbuf, uint16_t length) {
	/* USER CODE BEGIN 5 */
	switch (cmd) {
	case CDC_SEND_ENCAPSULATED_COMMAND:
		break;
	case CDC_GET_ENCAPSULATED_RESPONSE:
		break;
	case CDC_SET_COMM_FEATURE:
		break;
	case CDC_GET_COMM_FEATURE:
		break;
	case CDC_CLEAR_COMM_FEATURE:
		break;
	case CDC_SET_LINE_CODING:
		break;
	case CDC_GET_LINE_CODING:
		break;
	case CDC_SET_CONTROL_LINE_STATE:
		break;
	case CDC_SEND_BREAK:
		break;
	default:
		break;
	}

	return (USBD_OK);
	/* USER CODE END 5 */
}

/* I/Q byte classifier: MSB = 0 -> I, MSB = 1 (with I pending) -> Q */
static void iq_byte(uint8_t b) {
	if (!(b & 0x80)) { /* I */
		carry = b;
		have_carry = 1;
	} else if (have_carry) { /* Q */
		dmaBuf[wr] = ((uint32_t) (b & 0x7F) << 8) | carry;
		wr = (wr + 1) & (BUF_PAIRS - 1);
		have_carry = 0;
	}
}

static int8_t CDC_Receive_FS(uint8_t *Buf, uint32_t *Len) {
	/* USER CODE BEGIN 6 */
	uint32_t n = *Len;

	for (uint32_t i = 0; i < n; i++) {
		uint8_t b = Buf[i];

		switch (cmd_state) {
		case 0: /* normal I/Q stream */
			if ((b & 0x80) && !have_carry) { /* 1-byte with no I pending: header byte 1 */
				cmd_type = b;
				cmd_state = 1;
			} else {
				iq_byte(b);
			}
			break;
		case 1: /* header byte 2 must match */
			if (b == cmd_type) {
				cmd_state = 2;
			} else { /* not a header: back to stream */
				cmd_state = 0;
				iq_byte(b);
			}
			break;
		case 2: /* payload A (raw, any value) */
			cmd_hi = b;
			cmd_state = 3;
			break;
		case 3: {
			uint16_t w = ((uint16_t) cmd_hi << 8) | b;
			if (cmd_type == 0x80) {
				freq_word = w;
				freq_req = 1;
			} else if (cmd_type == 0xF0) {
				att_word = w;
				att_req = 1;
			}
		}
			cmd_state = 0;
			break;
		}
	}

	USBD_CDC_SetRxBuffer(&hUsbDeviceFS, &Buf[0]);
	if (free_pairs() >= 32)
		USBD_CDC_ReceivePacket(&hUsbDeviceFS);
	else
		rx_stalled = 1;

	return (USBD_OK);
	/* USER CODE END 6 */
}

uint8_t CDC_Transmit_FS(uint8_t *Buf, uint16_t Len) {
	uint8_t result = USBD_OK;
	/* USER CODE BEGIN 7 */
	USBD_CDC_HandleTypeDef *hcdc =
			(USBD_CDC_HandleTypeDef*) hUsbDeviceFS.pClassData;
	if (hcdc->TxState != 0) {
		return USBD_BUSY;
	}
	USBD_CDC_SetTxBuffer(&hUsbDeviceFS, Buf, Len);
	result = USBD_CDC_TransmitPacket(&hUsbDeviceFS);
	/* USER CODE END 7 */
	return result;
}

static int8_t CDC_TransmitCplt_FS(uint8_t *Buf, uint32_t *Len, uint8_t epnum) {
	uint8_t result = USBD_OK;
	/* USER CODE BEGIN 13 */
	UNUSED(Buf);
	UNUSED(Len);
	UNUSED(epnum);
	/* USER CODE END 13 */
	return result;
}

/* USER CODE BEGIN PRIVATE_FUNCTIONS_IMPLEMENTATION */

/* USER CODE END PRIVATE_FUNCTIONS_IMPLEMENTATION */

/**
 * @}
 */

/**
 * @}
 */
