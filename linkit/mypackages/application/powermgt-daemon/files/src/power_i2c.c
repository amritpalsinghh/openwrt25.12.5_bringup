/*
* @file power_i2c.c
*
* @brief This is source file for I2C communication functions
* This I2C communication functions used by power management daemon.
*
*/

#include "power_i2c.h"
#include <errno.h>

#define I2C_BUS 0



/*******************************************************************************************************
 *
 * @brief   This function read a single byte from designated register
 *
 * @param   i_ui8_deviceAddress input device address
 * @param   i_ui8_registerAddress input register address
 * @param   o_ui8_data returns a single byte
 *
 * @return  On success, returns 0, error code otherwise
 *
*******************************************************************************************************/
int PowerMgtI2CReadByte(uint8_t i_ui8_deviceAddress, uint8_t i_ui8_registerAddress, uint8_t* o_ui8_data)
{   int l_i_status = -1;
    mraa_i2c_context powermgt_i2c_init = NULL;

    do
    {   /* Optical Switch Init*/
        powermgt_i2c_init = mraa_i2c_init(I2C_BUS);
        if (NULL == powermgt_i2c_init)
        {   break;
        }

        if (mraa_i2c_address(powermgt_i2c_init, (i_ui8_deviceAddress>>1)) != 0)
        {   break;
        }
        /* Read the register */
        l_i_status = mraa_i2c_read_bytes_data(powermgt_i2c_init, i_ui8_registerAddress, o_ui8_data, 1);
        if(l_i_status == -1 && errno == 6)
        {   l_i_status = -2;
            break;
        }
        else if(l_i_status == -1)
        {   break;
        }

        l_i_status = 0;
    }
    while(0);

    if(powermgt_i2c_init)
    {   mraa_i2c_stop(powermgt_i2c_init);
    }

    return l_i_status;
}
