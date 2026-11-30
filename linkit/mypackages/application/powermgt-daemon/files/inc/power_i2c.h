/*
* @file power_i2c.h
*
* @brief I2C header file for Power management daemon which contains all function prototype and inclusion of headers.
*
*/


#ifndef POWER_I2C_H_
#define POWER_I2C_H_

/* mraa header */
#include "mraa/i2c.h"

/*******************************************************************************************************
 *
 * @brief   This function read a single byte from designated register
 *
 * @param   i_ui8_deviceAddress input device address
 * @param   i_ui8_registerAddress input register address
 * @param   o_ui8_data returns a single byte
 *
 * @return  On success, returns SFP_SUCCESS, error code otherwise
 *
*******************************************************************************************************/
int PowerMgtI2CReadByte(uint8_t i_ui8_deviceAddress, uint8_t i_ui8_registerAddress, uint8_t* o_ui8_data);

#endif
