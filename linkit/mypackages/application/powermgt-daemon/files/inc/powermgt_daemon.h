/***********************************************************************
*	@file	powermgt_daemon.h
*	@brief	powermgt daemon to control status(on/off) of the SFP, CTM and
*			OTDR
*
*	This file contains API related to OTDR, CTM and SFP power management
*
***********************************************************************/

#ifndef POWER_MGTDAEMON_H
#define POWER_MGTDAEMON_H

/* standard header includes */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <math.h>
#include <stdbool.h>
#include <pthread.h>

//#define __PWRMGTDEBUG

#ifdef __PWRMGTDEBUG
#define DEBUG(x...)  \
        printf("powermgt-daemon : File: [%s] Func: [%s] line: [%d]: ",__FILE__, __FUNCTION__, __LINE__);\
        printf(x);
#else
# define DEBUG(x...) do {} while (0)
#endif

/* mraa header, I2c Library */
#include "mraa/i2c.h"

/*i2c bus */
#define I2C_BUS 0

#define PCF857X_ADDR 0x27
#define PCF_DATA_LEN 2


/*Response Codes*/
#define POWERMGT_SUCCESS			0

#define MAX_BUFFER_SIZE				256


typedef enum
{   POWERMGT_ERROR = 1,
    POWERMGT_INIT_ERROR,
    POWERMGT_DEINIT_ERROR,
    POWERMGT_FREQUENCY_ERROR,
    POWERMGT_CHECK_INIT_ERROR,
    POWERMGT_SET_ADDR_ERROR,
    POWERMGT_READ_ERROR,
    POWERMGT_WRITE_ERROR,
    POWERMGT_WRONG_CMD_ERROR,

    POWERMGT_MAX_ERROR
} E_PWRMGT_ERROR;

static  const uint8_t *g_cui8_pwrMgtErrStr[POWERMGT_MAX_ERROR] =
{   "POWERMGT_SUCCESS",												// make the index adjustment
    "POWERMGT_ERROR",
    "POWERMGT_INIT_ERROR",
    "POWERMGT_DEINIT_ERROR",
    "POWERMGT_FREQUENCY_ERROR",
    "POWERMGT_CHECK_INIT_ERROR",
    "POWERMGT_SET_ADDR_ERROR",
    "POWERMGT_READ_ERROR",
    "POWERMGT_WRITE_ERROR",
    "POWERMGT_WRONG_CMD_ERROR"
};



/**************************************************************************************************
 * @brief   This function initializes bus and context
 *          initialize the global i2c context as a structure.
 *          If the bus cannot be initialized then initialize the context to NULL
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int PowerManagementInit(void);

/**************************************************************************************************
 *
 * @brief   This function deinitialize the global i2c context
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int PowerManagementDeInit(void);

/**************************************************************************************************
 *
 * @brief   This function POWER-OFF OTDR
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int otdrPwrOff();
/**************************************************************************************************
 *
 * @brief   This function POWER-ON OTDR
 *
 * @param	 i_b_forceON	force ON flag
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int otdrPwrOn(bool i_b_forceON);
/**************************************************************************************************
 *
 * @brief   This function POWER-OFF SFP
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int SFPPwrOff();
/**************************************************************************************************
 *
 * @brief   This function POWER-ON SFP
 *
 * @param	 i_b_forceON	force ON flag
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int SFPPwrOn(bool i_b_forceON);
/**************************************************************************************************
 *
 * @brief   This function POWER-OFF CTM
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int OCMPwrOff();
/**************************************************************************************************
 *
 * @brief   This function POWER-ON CTM
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int OCMPwrOn();

/**************************************************************************************************
 *
 * @brief   This function reset OCM
 *
 * @return  On success, returns POWERMGT_SUCCESS, error code otherwise
 *
 **************************************************************************************************/
int OCMReset(void);


#endif
