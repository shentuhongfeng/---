//-----------------------------------------------------------------------------
// \file    evmomapl138_i2c.c
// \brief   implementation of a i2c driver for OMAP-L138.
//
//-----------------------------------------------------------------------------

#include "stdio.h"
#include "types.h"
#include "evmomapl138.h"
#include "evmomapl138_i2c.h"
#include "evmomapl138_timer.h"

//-----------------------------------------------------------------------------
// Private Defines and Macros
//-----------------------------------------------------------------------------
extern void CLR_TPn(char n);

// pinmux defines.
#define PINMUX_I2C0_REG       (4)
#define PINMUX_I2C0_MASK      (0x0000FF00)
#define PINMUX_I2C0_VAL       (0x00002200)
#define PINMUX_I2C1_REG       (4)
#define PINMUX_I2C1_MASK      (0x00FF0000)
#define PINMUX_I2C1_VAL       (0x00440000)
// i2c bus timeout.
#define I2C_TIMEOUT           (500)

static i2c_clk_e g_clock_rate;

/***************************************************************
初始化I2C接口
 参数：
*i2c 定义I2C0和I2C1的寄存器基地址  
in_clock_rate：枚举类型，定义了I2C的时钟速率

注：I2C0  使用旁路时钟，即外部晶振时钟，这里24MHz
    I2C1  使用PLL0_SYSCLK4,这里300MHz/4=75MHz
***************************************************************/
uint32_t I2C_init(i2c_regs_t *i2c, i2c_clk_e in_clock_rate)
{
   //set the pinmux for the given i2c port.
   switch ((uint32_t)i2c)
   {
      case I2C0_REG_BASE:
         EVMOMAPL138_pinmuxConfig(PINMUX_I2C0_REG, PINMUX_I2C0_MASK, PINMUX_I2C0_VAL);
         break;
      case I2C1_REG_BASE:
         EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_I2C1, PSC_ENABLE);
         EVMOMAPL138_pinmuxConfig(PINMUX_I2C1_REG, PINMUX_I2C1_MASK, PINMUX_I2C1_VAL);
         break;
      default:
         return (ERR_INIT_FAIL);
   }
   
   //set global clock rate for future use.
   g_clock_rate = in_clock_rate;

   //put i2c in reset.
   i2c->ICMDR = 0;
   
   //set prescaler for interal i2c clock. 
   switch ((uint32_t)i2c)
   {
      case I2C0_REG_BASE:
	  	i2c->ICPSC = 2;   // 24MHz/(2+1) = 8MHz  
	  	break;
	  case I2C1_REG_BASE:
	  	i2c->ICPSC = 9;   // 75MHz/(9+1) = 7.5MHz  
	  	break;
	  default:
        return (ERR_INIT_FAIL);
   }
   
   switch ((uint32_t)i2c)
   {
      case I2C0_REG_BASE:   
		switch (in_clock_rate)
		{
		     // set prescaler and clock dividers to precomputed values for
		     // input clock rate.
		     case I2C_CLK_100K:
		       i2c->ICCLKL = 35;
		       i2c->ICCLKH = 35;
		       break;  
		     case I2C_CLK_400K:
		       i2c->ICCLKL = 5;
		       i2c->ICCLKH = 5;
		       break;
		 }
		 break;
	  case I2C1_REG_BASE:
		switch (in_clock_rate)
		{
		     // set prescaler and clock dividers to precomputed values for
		     // input clock rate.
		     case I2C_CLK_100K:
		       i2c->ICCLKL = 30;
		       i2c->ICCLKH = 35;
		       break;  
		     case I2C_CLK_400K:  //这里实际使用的时钟为300K，应为7500/300=25
		       i2c->ICCLKL = 5;
		       i2c->ICCLKH = 10;
		       break;
		 }
		 break; 
	  default:
         return (ERR_INIT_FAIL);
   }
   
   i2c->ICSTR=i2c->ICSTR;//step7

	while(i2c->ICIVR);
	i2c->ICIMR=0X20;//SCD 中断使能
   // release i2c from reset.
   SETBIT(i2c->ICMDR, IRS);

   return (ERR_NO_ERROR);
}

//-----------------------------------------------------------------------------
// \brief   read data from i2c bus.
//
// \param   i2c_regs_t *i2c - pointer to reg struct for the desired i2c port.
//
// \param   uint16_t in_addr - i2c address to read from.
//
// \param   uint8_t *dest_buffer - pointer to memory to copy the data being received.
//
// \param   uint16_t in_length - number of bytes to receive.
//
// \return  uint32_t
//    ERR_NO_ERROR - input in bounds, data received.
//    ERR_INVALID_PARAMETER - null pointers.
//-----------------------------------------------------------------------------
uint32_t I2C_read(i2c_regs_t *i2c, uint16_t in_addr, uint8_t *dest_buffer, uint16_t in_length, uint8_t chk_busy)
{
   uint32_t rtn = ERR_INVALID_PARAMETER;

   if ((i2c != NULL) && (dest_buffer != NULL))
   {
      uint32_t cnt = 0;
      uint16_t i;

      // wait for bus to be clear...we may want to skip this depending on which
      // device we are talking to. see device datasheets for more info.
/////      USTIMER_delay(1000);
      if (chk_busy)
         while (CHKBIT(i2c->ICSTR, BB)) {}

      // set byte count and slave address.
      i2c->ICCNT = in_length;
      i2c->ICSAR = in_addr;

      // configure i2c for master receive mode and release from reset.
      i2c->ICMDR = STT | MST | ICMDR_FREE | IRS;

      // receive data one byte at a time.
      for (i = 0; i < in_length; i++)
      {
         // do not want to send an ack on last byte.
         if (i == (in_length - 1))
         {
            SETBIT(i2c->ICMDR, NACKMOD);
         }

         // wait for data to be received.
         cnt = 0;
         do
         {
            if (cnt++ > I2C_TIMEOUT)
            {
               // timed out waiting for data...reinit and return error.
               I2C_init(i2c, g_clock_rate);
               return (ERR_TIMEOUT);
            }
         } while (!CHKBIT(i2c->ICSTR, ICRRDY));

         dest_buffer[i] = i2c->ICDRR;
      }

      // send stop condition.
      SETBIT(i2c->ICMDR, STP);

      rtn = ERR_NO_ERROR;
   }

   return (rtn);
}

/**********************************************************************************
 I2C的数据发送
 *i2c 选择I2C0或者I2C1的基地址
 in_addr 发送从设备的从地址
 *src_buffer 设置数据首地址
 in_length 设置数据个数
 set_stop 现在默认设置为1
**********************************************************************************/
uint32_t I2C_write(i2c_regs_t *i2c, uint16_t in_addr, uint16_t *src_buffer, uint16_t in_length)
{
  // uint32_t rtn ;//= ERR_INVALID_PARAMETER;

   if ((i2c != NULL) && (src_buffer != NULL))
   {
      uint32_t cnt = 0;
      uint16_t i=0;

      while ((CHKBIT(i2c->ICSTR, BB))) 
      {
       	 i++;
      	 if(i==500)
      	 {
      	 	i=0;
      	 	I2C_init(i2c, g_clock_rate);
      	 	return (1);
      	 }     
      }
      //CLRBIT(i2c->ICMDR, MST);
      i2c->ICMDR |= MST;
      asm(" nop");
      asm(" nop");
      asm(" nop");
      i=0;
      while(!(CHKBIT(i2c->ICMDR,MST)))
      {
      	 i2c->ICMDR |= MST;
      	 i++;
      	 asm(" nop");
      	 if(i==500)
      	 {
      	 	i=0;
      	 	I2C_init(i2c, g_clock_rate);
      	 	return (1);
      	 }
      }
      //set byte count and slave address.
      //while((i2c->ICIVR)==6)
      i2c->ICCNT = in_length;
      i2c->ICSAR = in_addr;

      //configure i2c for master transmit mode and release from reset.
      i2c->ICMDR = ICMDR_FREE | STT | MST | TRX | IRS | STP;// STP

	  asm(" nop");
	  asm(" nop");
	  asm(" nop");
	       
      //transmit data one byte at a time.
      for (i = 0; i < in_length; i++)
      {         
         i2c->ICDXR = src_buffer[i];
         // wait for data to be copied to shift register.
         cnt = 0;
         do
         {
            if (cnt++ > I2C_TIMEOUT)
            {
               // timed out waiting for data...reinit and return error.
               I2C_init(i2c, g_clock_rate);
               return (1);
            }
         } while (!CHKBIT(i2c->ICSTR, ICXRDY));
      }
      while( !((i2c->ICIVR) == 6) );
   }
   return (0);
}

