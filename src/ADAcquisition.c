#include "ADAcquisition.h"
#include "MemoryDef.h"
#include "evmomapl138_uPP.h"
#include "C6748.h"
#include "RegValDef.h"
#include "evmomapl138_emif.h"
#include "hw_types.h"
#include "edma.h"
#include "interrupt.h"
#include "psc.h"
#include "soc_C6748.h"
#include "evmomapl138_gpio.h"
#include "evmomapl138_i2c.h"
#include "evmomapl138_timer.h"
#include "evmomapl138_uart.h"
#include "spi.h"
#include "syn.h"

static unsigned int regionId;
static unsigned char ReceiveStartFlag=0;
unsigned int WrLineCount=0;
long int RWCount = 0;
unsigned short tt = 0,nn=0;
unsigned short cmdbuf[1024]={0};


void UPPCHA_init(void);
//static void hedma3Config(signed short *srcAddr,signed short *destAddr);
static void hcallback(unsigned int tccNum, unsigned int status, void *appData);
static void GPIO_config(void);
static void EMIF_init(void);
static void SPI1_init(void);
static void SPI0_init(void);
static void ReceiveCommand(void);
static void UartDMAConfig(uint16_t *UartData, uint32_t UartDataLength);
static void InitParam();
void OsiTimer(unsigned short OsiTime);
void FAutoDGC(uint16_t *CheakData,uint16_t CurrentPos);

//Callback Function   edma3 ch0                                
void (*cb_Fxn[EDMA3_NUM_TCC])(unsigned int tcc,unsigned int status, void *appData); 
//Callback Function   edma3 ch1                                
void (*hcb_Fxn[EDMA3_NUM_TCC])(unsigned int tcc,unsigned int status, void *appData);

/*******************************************************
 *主程序
*******************************************************/
void ADAcquisition()
{
	register uint8_t temp=0;
	unsigned short temp1=0;
	//unsigned short temp2=0;
	//unsigned int i= 0;
	PSCModuleControl(SOC_PSC_1_REGS, 0, 0, PSC_MDCTL_NEXT_ENABLE);
	PSCModuleControl(SOC_PSC_1_REGS,21, 0, PSC_MDCTL_NEXT_ENABLE);
    PSCModuleControl(SOC_PSC_0_REGS, 0, 0, PSC_MDCTL_NEXT_ENABLE);
    PSCModuleControl(SOC_PSC_0_REGS, 1, 0, PSC_MDCTL_NEXT_ENABLE);
	SetupINTCInt();	
	EMIF_init();
	EDMA3Init(SOC_EDMA30CC_0_REGS, evtQ);//SOC_EDMA31CC_0_REGS
	UPPCHA_init();
	USTIMER_init();
	SPI1_init();
	SPI0_init();
	I2C_init(I2C0, I2C_CLK_100K);
	UART_init(UART0, 9600);
	GPIO_config();	//由于upp和gpio复用，所以GPIO配置要放在upp初始化后面
	*(CS4_EP4USB_WRITEPKTEND) = 0;
	*(CS4_EP6USB_WRITEPKTEND) = 0; 
	UPP->UPID0 = (uint32_t)&ddr_buffer;   //add next DMA transfer(uint32_t)& (*(recva_buffer+(512*WrLineCount)))
	UPP->UPID1 = 0x40000400;   			   //100 lines 1024 bytes per line
	UPP->UPID2 = 0x00000400;   			   //1024 offset between lines
	usb_dst=(signed short *)CS4_EP6USB_WRITEDATA; 
	InitParam();
	*(CS3_SET_DGC) = 4095; //DSP处理板内置增益调整为一半	
	I2C_write(I2C0, FDGCVAL[0], &FDGCVAL[1], 2);	
	USTIMER_delay(30);//不加延迟会出现漏发现象
	I2C_write(I2C0, CCLONOFFVAL[0], &CCLONOFFVAL[1], 2); //RA0 1
	USTIMER_delay(30);
	I2C_write(I2C0, RA1L[0], &RA1L[1], 2); //RA1 0
	USTIMER_delay(30);	
	I2C_write(I2C0, RB0H[0], &RB0H[1], 2); //RB0 1
	USTIMER_delay(30);
	I2C_write(I2C0, RB1H[0], &RB1H[1], 2); //RB1 1
	USTIMER_delay(30);		
	I2C_write(I2C0, COREONOFFVAL[0], &COREONOFFVAL[1], 2); //RA2 0
	*(CS3_SET_ADCLK) = 50;
	*(CS3_SET_ADCLK) = 25;
	*(CS3_SET_WKMOD) = 1;
	while(1)
	{	

		temp = *(CS4_EP2USB_READFLAG);					
		if((temp & 0x4) == 0x4)
		{
			ReceiveCommand();
			/*if(ReceiveStartFlag == 1)
			{
				temp = *(CS4_EP4USB_READFLAG);
				nn++;

				if((temp & 0x4) == 0x0)
				{
					tt++;
					*CS4_EP4USB_WRITEDATA = 0xaa55;
					*CS4_EP4USB_WRITEDATA = tt;
					*CS4_EP4USB_WRITEDATA = temp;

					for(i=3;i<255;i++)
						*CS4_EP4USB_WRITEDATA = i;
					*(CS4_EP4USB_WRITEPKTEND) = 0;
				}
			}*/
		}	
		if(ReceiveStartFlag == 1) //() || (c_OsiParam.OpenOsiFlag == 1)
		{
		    INVERSE_TPn(1);
		    WrLineCount = ((((UPP->UPIS1) >> 16) & 0xffff) - 1);
		    Par_DDR.WrIndex = (WrLineCount << 9);	
		    if(WrLineCount == 16384)  // 永远不可能等于 16384!
		    {

			    UPP->UPID0 = (uint32_t)&ddr_buffer;  //add next DMA transfer(uint32_t)& (*(recva_buffer+(512*WrLineCount)))
				UPP->UPID1 = 0x40000400;   			   //100 lines 1024 bytes per line
				UPP->UPID2 = 0x00000400;   			   //1024 offset between lines			
		    	UPP->UPPCR |= 0x08;		  
		    }	
			RWCount=((WrLineCount<<9)-Par_DDR.RdIndex)&PAR_AND;											
			if(RWCount > Par_DDR.DealLth)
			{
				INVERSE_TPn(2);
				DealCBL();
														
				//发送声波信号
				if(usbcnt > 0)
				{
					temp = *(CS4_EP4USB_READFLAG);
					if((temp & 0x4) == 0x0)
					{
						temp1 = usbcnt - 128*sonicn;
						if(temp1 >= 128)
						{


								/*tt++;
								*CS4_EP4USB_WRITEDATA = 0xaa55;
								*CS4_EP4USB_WRITEDATA = tt;
								*CS4_EP4USB_WRITEDATA = nn;
								*CS4_EP4USB_WRITEDATA = sonicn;
								*CS4_EP4USB_WRITEDATA = temp1;
								*CS4_EP4USB_WRITEDATA = usbcnt;

								for(i=6;i<128;i++)
									*CS4_EP4USB_WRITEDATA = i;
								*(CS4_EP4USB_WRITEPKTEND) = 0;*/



							INVERSE_TPn(3);
							memcpy((void*)CS4_EP4USB_WRITEDATA,&usb_buffer[128*sonicn],256);
							*(CS4_EP4USB_WRITEPKTEND) = 0;
							sonicn++;
						}
						else
						{
							INVERSE_TPn(0);
							if(sonicn > 0)
							{
								INVERSE_TPn(4);
								//nn++;
								usbcnt = usbcnt - 128*sonicn;
								memcpy(&usb_buffer[0],&usb_buffer[128*sonicn],usbcnt*2);
								sonicn = 0;
							}
						}
					}
				}
				
				//发送GR监测信号
			/*	if((usbplusecnt > 0) )//&& (usbcnt == 0)
				{
					temp = *(CS4_EP6USB_READFLAG);
					if((temp & 0x4) == 0x00 && (usbpluseflag == 1))
					{
						temp1 = usbplusecnt - 128*plusen;
						if(usbplusecnt >= 128)
						{
							tt++;
							*CS4_EP6USB_WRITEDATA = 0xaa55;
							*CS4_EP6USB_WRITEDATA = tt;
							*CS4_EP6USB_WRITEDATA = nn;
							*CS4_EP6USB_WRITEDATA = plusen;
							*CS4_EP6USB_WRITEDATA = temp1;
							*CS4_EP6USB_WRITEDATA = usbplusecnt;

							for(i=6;i<128;i++)
								*CS4_EP6USB_WRITEDATA = i;
							*(CS4_EP6USB_WRITEPKTEND) = 0;
							plusen++;
						}
						else
						{
							if(usbpluseflag == 1)
							{
								nn++;
								usbplusecnt = usbplusecnt - 128*plusen;
								memcpy(&usb_plusebuffer[0],&usb_plusebuffer[128*plusen],usbplusecnt*2);
								plusen = 0;
							    usbplusecnt = 0;	
							    plusen=0;
							    usbpluseflag = 0;
							}				    
						}
					}
				}*/

				//发送GR监测信号
				if((usbplusecnt > 0) )//&& (usbcnt == 0)
				{
					temp = *(CS4_EP6USB_READFLAG);
					if((temp & 0x4) == 0x00 && (usbpluseflag == 1))
					{
						if(usbplusecnt >= 512)
						{
							memcpy((void*)CS4_EP6USB_WRITEDATA,&usb_plusebuffer[512*plusen],512*2);
							usbplusecnt = usbplusecnt - 512;
							plusen++;
						}
						else
						{
							if(usbpluseflag == 1)
							{
							    memcpy((void*)CS4_EP6USB_WRITEDATA,&usb_plusebuffer[512*plusen],usbplusecnt*2);
							    *(CS4_EP6USB_WRITEPKTEND) = 0;
							    usbplusecnt = 0;
							    plusen=0;
							    usbpluseflag = 0;
							}
						}
					}
				}
				//if(usbplusecnt > 1024*15)
				//{
				//    usbplusecnt= 0;
				//}
			}		
		}
		else
		{
			WrLineCount=0;
			RWCount = 0;
		}			
	}		
}

/******************************************************************
 * 初始化EMIF  用CS4将数据传输到USB中
******************************************************************/
void EMIF_init()	
{
   // enable the psc and configure pinmux for nor.
   EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_EMIFA, PSC_ENABLE);
   EVMOMAPL138_pinmuxConfig(PINMUX_EMIFA_NOR_REG_0, PINMUX_EMIFA_NOR_MASK_0, PINMUX_EMIFA_NOR_VAL_0);
   EVMOMAPL138_pinmuxConfig(PINMUX_EMIFA_NOR_REG_1, PINMUX_EMIFA_NOR_MASK_1, PINMUX_EMIFA_NOR_VAL_1);
   EVMOMAPL138_pinmuxConfig(PINMUX_EMIFA_NOR_REG_2, PINMUX_EMIFA_NOR_MASK_2, PINMUX_EMIFA_NOR_VAL_2);
   EVMOMAPL138_pinmuxConfig(PINMUX_EMIFA_NOR_REG_3, PINMUX_EMIFA_NOR_MASK_3, PINMUX_EMIFA_NOR_VAL_3);
   EVMOMAPL138_pinmuxConfig(PINMUX_EMIFA_NOR_REG_4, PINMUX_EMIFA_NOR_MASK_4, PINMUX_EMIFA_NOR_VAL_4);
   EVMOMAPL138_pinmuxConfig(PINMUX_EMIFA_NOR_REG_5, PINMUX_EMIFA_NOR_MASK_5, PINMUX_EMIFA_NOR_VAL_5);
   EVMOMAPL138_pinmuxConfig(PINMUX_EMIFA_NOR_REG_6, PINMUX_EMIFA_NOR_MASK_6, PINMUX_EMIFA_NOR_VAL_6);
   EVMOMAPL138_pinmuxConfig(PINMUX_EMIFA_NOR_REG_7, PINMUX_EMIFA_NOR_MASK_7, PINMUX_EMIFA_NOR_VAL_7); 
   EMIFA->CE2CFG =0x3FFFFFFD;
   EMIFA->CE3CFG = (0 << 31) |(0 << 30) |( 2 << 26) | (3 << 20) | (2 << 17) | (2 << 13) | (3 << 7) | (2 << 4) | (2 << 2) | 1; 
   EMIFA->CE4CFG = (0 << 31) |(0 << 30) |( 2 << 26) | (3 << 20) | (2 << 17) | (2 << 13) | (3 << 7) | (2 << 4) | (2 << 2) | 1;   
   EMIFA->CE5CFG = (0 << 31) |(0 << 30) |( 2 << 26) | (3 << 20) | (2 << 17) | (2 << 13) | (3 << 7) | (2 << 4) | (2 << 2) | 1; 
}

/****************************************************************************
 * 初始化EDMA3配置，但在程序中地址可以随便设，没有影响，该程序暂时未用
****************************************************************************/
void EDMA_init(unsigned int baseAdd,unsigned int queNum)
{
    unsigned int count = 0;
    unsigned int i = 0;   
    regionId = (unsigned int)1u;//按照datasheet说明CC0,为0；CC1，为1
    /* Clear the Event miss Registers                                       */
    HWREG(baseAdd + EDMA3CC_EMCR) = EDMA3_SET_ALL_BITS;
    HWREG(baseAdd + EDMA3CC_EMCRH) = EDMA3_SET_ALL_BITS;
    HWREG(baseAdd + EDMA3CC_QEMCR) = EDMA3_SET_ALL_BITS;
    /* Clear CCERR register                                                 */
    HWREG(baseAdd + EDMA3CC_CCERRCLR) = EDMA3_SET_ALL_BITS;
    /* FOR TYPE EDMA*/ 
    /* Enable the DMA (0 - 64) channels in the DRAE and DRAEH register */      
    HWREG(baseAdd + EDMA3CC_DRAE(regionId)) = EDMA3_SET_ALL_BITS;
    HWREG(baseAdd + EDMA3CC_DRAEH(regionId)) = EDMA3_SET_ALL_BITS;
    if((EDMA_REVID_AM335X == EDMAVersionGet()))
    {           
    	for(i = 0; i < 64; i++)
        {
              /* All events are one to one mapped with the channels */
              HWREG(baseAdd + EDMA3CC_DCHMAP(i)) = i << 5;
        }
	}
    /* Initialize the DMA Queue Number Registers */
    for (count = 0;count < SOC_EDMA3_NUM_DMACH; count++)
    {
         HWREG(baseAdd + EDMA3CC_DMAQNUM(count >> 3u)) &= EDMA3CC_DMAQNUM_CLR(count);
         HWREG(baseAdd + EDMA3CC_DMAQNUM(count >> 3u)) |= EDMA3CC_DMAQNUM_SET(count,queNum);
    }
    /* FOR TYPE QDMA */
    /* Enable the DMA (0 - 64) channels in the DRAE register                */
    HWREG(baseAdd + EDMA3CC_QRAE(regionId)) = EDMA3_SET_ALL_BITS;
    /* Initialize the QDMA Queue Number Registers                           */
    for (count = 0;count < SOC_EDMA3_NUM_QDMACH; count++)
    {
        HWREG(baseAdd + EDMA3CC_QDMAQNUM) &= EDMA3CC_QDMAQNUM_CLR(count);
        HWREG(baseAdd + EDMA3CC_QDMAQNUM) |= EDMA3CC_QDMAQNUM_SET(count,queNum);
    }
}

/*******************************************************
 *将中断服务表程序加入到程序中，并使能DSP的全局中断程序
 * IntGlobalEnable()其实就是将总中断使能，即GIE位置1
*******************************************************/
 void SetupINTCInt(void)
{
    IntDSPINTCInit();
    IntGlobalEnable();
}

/**************************************************************
 *初始化UPP函数，该函数主要初始化UPP为A通道，16位数据线，接收模式
 *程序暂且没有使能UPP接收开始 
**************************************************************/
void UPPCHA_init()
{
    upp_config_t config;
    //UPXS2_t	* UPIS2r = (UPXS2_t *)&(UPP->UPIS2);
    //UPXS2_t	* UPQS2r = (UPXS2_t *)&(UPP->UPQS2);
    //uint32_t retVal = ERR_NO_ERROR;	
	//UPCTL
	config.UPCTL.value=0;
	//config.UPCTL.bits.IWB = 1;	    //16 bit interface,channel B interface width
	//config.UPCTL.bits.DPWB = 2;		//10 bit data,channel B bit width
	config.UPCTL.bits.DPFA = 0;     //Right-justified, zero extended  Channel A data packing format
	config.UPCTL.bits.DPWA = 0;     //16-bit    Channel A bit width
	config.UPCTL.bits.IWA = 1;      //16-bit interface  Channel A interface width
	config.UPCTL.bits.CHN = 0;		//Single channel mode,Only Channel A is active   Interface channel number
	config.UPCTL.bits.MODE = 0;		//0 all recv, 1 all xmit, 2 a recv b xmit, 3 a xmit b recv
	//UPICR
	config.UPICR.value=0;
	config.UPICR.bits.ENAA = 1;  //ENABLE signal is enabled
	config.UPICR.bits.STARTA = 1; //START signal is enabled
    //config.UPICR.bits.CLKDIVA = 14;	//Set DAC sampling freqency at 75/16 Mhz (4.6875MHz)
	//UPIVR
	config.UPIVR.value=0;
    //config.UPIVR.bits.VALB = 0x0000;  //Channel B idle value
	config.UPIVR.bits.VALA = 0x1234;  //Channel A idle value
	//UPTCR
	config.UPTCR.value=0;			//all values 0 for 64byte DMA bursts read / write
    //config.UPTCR.bits.RDSIZEQ =3;   //256 bytes    Read threshold for DMA Channel Q. 
	config.UPTCR.bits.RDSIZEI =3;   //256 bytes    Read threshold for DMA Channel I. 
	//UPDLB
	config.UPDLB.value=0;		    //no loopback				
	//UPIES							
	config.UPIES.value=0x00000000;	//Interrupt Enable Set for Channel I End-of-Window
	//UPPCR
	config.UPPCR.value = 0;				
	config.UPPCR.bits.EN = 0;		//disabled uPP
	config.UPPCR.bits.RTEMU = 1;	//allow emulator use
	config.UPPCR.bits.SOFT = 1;		//allow emulation	
    UPP_init(&config);
}

/********************************************************************
 * EDMA3_0_CC0_INT1中断完成服务程序的回调函数 
********************************************************************/
void callback(unsigned int tccNum, unsigned int status, void *appData)
{
    if(EDMA3_XFER_COMPLETE == status)
    {
        //该处写完成一帧数据传输的代码
    	//AddSelectFlag = 1;
    }
    else if(EDMA3_CC_DMA_EVT_MISS == status)
    {

    }
    else if(EDMA3_CC_QDMA_EVT_MISS == status)
    {

    }
}

/********************************************************************
 * EDMA3_1_CC0_INT1中断完成服务程序的回调函数 
********************************************************************/
void hcallback(unsigned int tccNum, unsigned int status, void *appData)
{
    if(EDMA3_XFER_COMPLETE == status)
    {
    	//该处写完成一帧数据传输的代码
    	//AddSelectFlag = 1;
    }
    else if(EDMA3_CC_DMA_EVT_MISS == status)
    {

    }
    else if(EDMA3_CC_QDMA_EVT_MISS == status)
    {

    }
}

/***************************************************************************
 * 配置EDMA3_1_CC0通道控制器   手动模式     A同步传输模式
 * 触发传输完成中断 EDMA3_1_CC0_INT1
***************************************************************************/
/*void hedma3Config(signed short *srcAddr,signed short *destAddr)
{
    volatile unsigned int index = 0;
    volatile unsigned int count = 0;
    EDMA3CCPaRAMEntry paramSet;
    unsigned int retVal = 0u;
    unsigned int acnt = 512;
    unsigned int bcnt = 1;
    unsigned int ccnt = 1;
    //Request DMA channel and TCC 
    retVal = EDMA3RequestChannel(SOC_EDMA31CC_0_REGS, USB_chType,USB_chNum, USB_tccNum, USB_evtQ);
    hcb_Fxn[USB_tccNum] = &hcallback; // Registering Callback Function    
    if (TRUE == retVal)
    {
        // Fill the PaRAM Set with transfer specific information 
  		paramSet.srcAddr    = (unsigned int)(srcAddr);
	    paramSet.destAddr   = (unsigned int)(destAddr);
        paramSet.aCnt = (unsigned short)(acnt*2);
        paramSet.bCnt = (unsigned short)bcnt;
        paramSet.cCnt = (unsigned short)ccnt;
        // Setting up the SRC/DES Index 
        paramSet.srcBIdx = (short)acnt;
        paramSet.destBIdx = (short)acnt;
        if (syncType == EDMA3_SYNC_A)
        {
            //A Sync Transfer Mode 
        	paramSet.srcCIdx = (short)acnt;
        	paramSet.destCIdx = (short)acnt;
        }
        else
        {
            //AB Sync Transfer Mode 
        	paramSet.srcCIdx = ((short)acnt * (short)bcnt);
            paramSet.destCIdx = ((short)acnt * (short)bcnt);
        }
        paramSet.linkAddr = (unsigned short)0xFFFFu;
        paramSet.bCntReload = (unsigned short)0u;       
		paramSet.opt =  (0 << 23) |(0 << 22) |(0 << 21) |(1 << 20) | (0 << 12) | (0 << 11) |(1 << 8) | (1 << 3)| (0 << 2) | (1 << 1) | (0 << 0);
        //Now, write the PaRAM Set.
        EDMA3SetPaRAM(SOC_EDMA31CC_0_REGS, USB_chNum, &paramSet);
    }        
    //Now enable the transfer as many times as calculated above.        
    retVal = EDMA3EnableTransfer(SOC_EDMA31CC_0_REGS, USB_chNum,EDMA3_TRIG_MODE_MANUAL);                                                                                              
}*/



/****************************************************************************
 * 设置DSP_TP为输出端口，初始化都为高电平
****************************************************************************/
void GPIO_config()
{
	static uint32_t gpio_bit;
    static gpio_regs_t *gpio_bank;
    EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_GPIO, PSC_ENABLE); 
	EVMOMAPL138_pinmuxConfig(PINMUX_BANK0_REG, PINMUX_BANK0_MASK, PINMUX_BANK0_VAL);
	EVMOMAPL138_pinmuxConfig(PINMUX_BANK1_REG, PINMUX_BANK1_MASK, PINMUX_BANK1_VAL);
	
	//DSP_TP全输出
	gpio_bank = ((gpio_regs_t *)GPIO_BANK01_BASE);
	gpio_bit = 0xFFFFFFFF;
	CLRBIT(gpio_bank->DIR, gpio_bit);
	
	//DSP_TP全高
	gpio_bank = ((gpio_regs_t *)GPIO_BANK01_BASE);
	gpio_bit = 0xFFFFFFFF;
	SETBIT(gpio_bank->OUT_DATA, gpio_bit); 
	
	//UPP_CHA_WAIT初始化为GPIO引脚，用于upp控制
	//EVMOMAPL138_pinmuxConfig(PINMUX_BANK13_REG, PINMUX_BANK0_MASK, PINMUX_BANK0_VAL);
}
/************************************************************
 * 发送AD5263数字电位器的SPI控制命令，格式固定
************************************************************/
void SPI1_init()
{
    spi_config_t spi1config;
    spi1config.mode = SPI_MODE_MASTER;
    spi1config.pin_option = SPI_4PIN_CS;
    spi1config.cs_active = SPI_CS_ACTIVE_LOW;
    spi1config.shift_dir = SPI_SHIFT_MSB;
    spi1config.polarity = 0;
    spi1config.phase = 1;
    spi1config.freq = 1000000;  //5M时钟
    SPI_init(SPI1,&spi1config);
}

/************************************************************
 * 将DSP控制命令传输给FPGA
 * 如16选1的多路开关，AD的采样时钟等
************************************************************/
void SPI0_init()
{
    spi_config_t spi0config;
    spi0config.mode = SPI_MODE_MASTER;
    spi0config.pin_option = SPI_4PIN_CS;
    spi0config.cs_active = SPI_CS_ACTIVE_LOW;
    spi0config.shift_dir = SPI_SHIFT_LSB;
    spi0config.polarity = 0;
    spi0config.phase = 1;
    spi0config.freq = 20000000;  //20M时钟（最大50M）
    SPI_init(SPI0,&spi0config);
}

/***************************************************************
 * 初始化Uart0的发送DMA传输
 * ************************************************************/
 void UartDMAConfig(uint16_t *UartData, uint32_t UartDataLength)
 {
 	struct EDMA3CC_PaRAM	*pEDMA3CC_PaRAM;
	
 	UART0->LCR &= (~(1<<8));
 	UART0->IER &= (~(1<<2));

	EDMA3_0_EECR = 0xffffffff;
	EDMA3_0_IECR = 0xffffffff;
	EDMA3_0_ICR = 0xffffffff;
	EDMA3_0_SECR = 0xffffffff;
	EDMA3_0_EMCR = 0xffffffff;
	EDMA3_0_ECR = 0xffffffff;

	pEDMA3CC_PaRAM = EDMA3_UART0TX;
	pEDMA3CC_PaRAM -> OPT = (1 << 20) | (0 << 12) | (0 << 8) | (1 << 2) | (1 << 1) | 0;
	pEDMA3CC_PaRAM -> SRC = (uint16_t *)UartData;
	pEDMA3CC_PaRAM -> A_B_CNT = (UartDataLength << 16) | 1;
	pEDMA3CC_PaRAM -> DST = (uint16_t *)(UART0);//(uint16_t *)ab;//(uint16_t *)(uart->THR);//(uart->RBR);(uint16_t *)ab;//
	pEDMA3CC_PaRAM -> SRC_DST_BIDX = (0 << 16) | 2;
	pEDMA3CC_PaRAM -> LINK_BCNTRLD = (UartDataLength << 16) | 0xffff;//(6 << 16) | 0xFFFF;
	pEDMA3CC_PaRAM -> SRC_DST_CIDX = 0;
	pEDMA3CC_PaRAM -> CCNT = 1;

    CLRBIT(UART0->PWREMU_MGMT, UTRST | URRST | 1);
    SETBIT(UART0->PWREMU_MGMT, UTRST | URRST | 1);
//	EDMA3_0_IESR |= (1 << 9);// Interrput Enable EDMA
	EDMA3_0_EESR |= (1 << 9);
		
 }
 
/***********************************************************
接收上位机发送下来的控制命令，并解析
新命令格式
***********************************************************/
void ReceiveCommand()
{
	register unsigned short i=0,j=0,d=0;
	unsigned short Frame_Buf[256]={0};
	unsigned short Cmd_Lth[256][16]={0};
	unsigned short Cmd_Type=0,Frame_Lth=0;
	unsigned char IICLostCnt=0;
	Cmd_Type = *(CS4_EP2USB_READDATA);
	//cmdbuf[tt]=Cmd_Type;/////////////
	//tt++;//////////////////
	if( (Cmd_Type & 0xfff0) != 0xff00 )
	{
		return;
	}		
	temp = *(CS4_EP2USB_READFLAG);
	d=0;				
	while((temp & 0x4) != 0x4)
	{
		temp = *(CS4_EP2USB_READFLAG);
		if(d==1000)
		{
			d=0;
			return;
		}
		else
		{
			d++;
		}
	}
	Frame_Lth = *(CS4_EP2USB_READDATA);
	//cmdbuf[tt]=Frame_Lth;///////////
	//tt++;////////////////
	if(Frame_Lth > 256)
	{
		return;
	}		
	for(i=0;i<Frame_Lth;i++)
	{
		temp = *(CS4_EP2USB_READFLAG);
		d=0;				
		while((temp & 0x4) != 0x4)
		{
			temp = *(CS4_EP2USB_READFLAG);
			if(d==1000)
			{
				d=0;
				return;
			}
			else
			{
				d++;
			}
		}
		Frame_Buf[i] = *(CS4_EP2USB_READDATA);
	}
	if(Cmd_Type == 0xFF00 || Cmd_Type == 0xFF04)
	{
	
	}
	else
	{
		d=0;
		j=0;
		while( d != Frame_Lth)//k != Frame_Lth  k = Frame_Lth
		{
			Cmd_Lth[j][0]=Frame_Buf[d]; //地址
			Cmd_Lth[j][1]=Frame_Buf[d+1];	//长度
			for(i=0;i<Cmd_Lth[j][1];i++)
			{
				Cmd_Lth[j][i+2] = Frame_Buf[d+2+i]; //数据
			}
		    d = d + Cmd_Lth[j][1]+2;
	        j++;
	        if(d>Frame_Lth)
	        {
	        	//CLR_TPn(10); //命令解析出现错误
	        	return;
	        }
		}
	}
	       /* for(i=0;i<Frame_Lth;i++)
			{		
				cmdbuf[tt]=	Frame_Buf[i];	
				tt++;					
			}	
            nn++;*/
	
	
	switch(Cmd_Type)
	{
		case 0xff00:
		{
			if(Frame_Buf[0] == 1)
			{
			 	//更新解码参数
			 	//c_DecodeParam.Syn_Lth = Frame_Buf[2];
			 	//c_DecodeParam.Dec_Lth = Frame_Buf[3];
			 	//c_DecodeParam.Slop    = Frame_Buf[4];
			 	//c_DecodeParam.Adjust  = Frame_Buf[5];			 	
			}			
			if(Frame_Buf[1] == 1)
			{
				//开始解码程序   
				WrLineCount=0;			    
				Initial();
			    UPP->UPPCR &= ~(0x00000010);
			    UPPCHA_init();
			    UPP->UPID0 = (uint32_t)&ddr_buffer;  //add next DMA transfer(uint32_t)& (*(recva_buffer+(512*WrLineCount)))
				UPP->UPID1 = 0x40000400;   			   //100 lines 1024 bytes per line
				UPP->UPID2 = 0x00000400;   			   //1024 offset between lines		
			    UPP->UPPCR |= 0x08;
			    ReceiveStartFlag = 1; 
			    *(CS3_SET_BLKLTH) = 512;	//upp长度 
			    *(CS3_SET_BLKLTH) = 1;	 
			    usbcnt=0;
			    usbplusecnt = 0;
			    usbpluseflag=0;
			    sonicn=0;	
			    plusen=0;
			    sonicnflag =1;	
			}
			else
			{
				//结束解码程序
			    ReceiveStartFlag = 0;
		    	UPP->UPPCR &= ~(0x00000008);
		    	*(CS3_SET_BLKLTH) = 512;	//upp长度 
		    	*(CS3_SET_BLKLTH) = 3;	//使upp fifo一直处于复位状态				
			}	
		}
		break;
		case 0xff01: //I2C
		{
			IICLostCnt = 0;
			//for(i=0;i<j;i++)
			i=0;
			while(i<j)
			{
				if((I2C_write(I2C0, Cmd_Lth[i][0], &Cmd_Lth[i][2], Cmd_Lth[i][1])))
				{
						IICLostCnt+=1;
						if(IICLostCnt>2)
						{	
							i=j;
						}
						USTIMER_delay(10);
				}
				else 
				{
					IICLostCnt=0;
					if( (Cmd_Lth[i][0] == 0x2c) && (Cmd_Lth[i][2] == 0x60) )
					{
						FDGCVAL[2] = Cmd_Lth[i][3];						
					}
					i+=1;
					USTIMER_delay(10);					
				}
			}			
		}
		break;
		case 0xff02: //串口
		{
			UartDMAConfig(&Cmd_Lth[0][2], Cmd_Lth[0][1]);
		}
		break;
		case 0xff03: //FPGA
		{
			for(i=0;i<j;i++)
			{
				switch(Cmd_Lth[i][0])
				{
					case 0x01:
					{
						if(Cmd_Lth[i][1] == 5)
						{
						    *(CS3_SET_ADCH) = Cmd_Lth[i][2];  //通道数量
						    *(CS3_SET_ADCH) = Cmd_Lth[i][3];  //通道值
						    *(CS3_SET_ADCH) = Cmd_Lth[i][4];  //通道值
						    *(CS3_SET_ADCH) = Cmd_Lth[i][5];  //通道值
						    *(CS3_SET_ADCH) = Cmd_Lth[i][6];  //通道值
						}
						else
						{
							
						}							
					}
					break;
					case 0x02:
					{
					    if(Cmd_Lth[i][1] == 2)
					    {
					    	*(CS3_SET_ADCLK) = Cmd_Lth[i][2];  //低位
					    	*(CS3_SET_ADCLK) = Cmd_Lth[i][3];   //高位
//							ADDataCount = 2000000/Cmd_Lth[i][2];
					    }
					    else
					    {
					    
					    }  				
					}
					break;
					case 0x03:
					{
						*(CS3_SET_DGC) = Cmd_Lth[i][2];
//						DGCVAL = Cmd_Lth[i][2];
					}
					break;
					case 0x04:
					{
						*(CS3_SET_WKMOD) = Cmd_Lth[i][2];
					}
					break;
					case 0x06:
					{				
						*(CS3_SET_300HZ) = Cmd_Lth[i][1];
						for(j=0;j<Cmd_Lth[i][1];j++)
						{
							*(CS3_SET_300HZ) = Cmd_Lth[i][2+j];
						}
					}
					break;
					default:
					{
					
					}	
				}
			}
		}
		break;	
		case 0xff04:
		{
			if(Frame_Buf[0] == 1)
			{
				c_OsiParam.Sample_Lth = Frame_Buf[2];
				c_OsiParam.Sample_Grid = Frame_Buf[3];
			}
			else
			{
			
			}			
			if(Frame_Buf[1] ==1)
			{
				c_OsiParam.OpenOsiFlag = 1;
				*(CS4_EP6USB_WRITEPKTEND) = 0;
				usbplusecnt = 0;	
				plusen=0;
				usbpluseflag = 0;
				osiusbplusecnt = 0;
				OsiFlag =0;
			}
			else
			{
				c_OsiParam.OpenOsiFlag = 0;
			}
		}
		break;
		case 0xff05:
		{
			switch(Frame_Buf[0])
			{
				case 0xff01: //工作模式
				{
//					workmode =	Frame_Buf[2];
//					if(workmode==4)
//					{
//						TempCount=0;
//	                    TempTcCount1=0;
//	                    TempTcCount2=0;
//	                    TempTcCount=0;
//	                    TCNum=0;
//					}	
				}
				break;
				case 0xff02: //仪器类型定义
				{
//					for(i=2;i<Frame_Lth;i++)
//					{
//						ToolEn[i-2] = Frame_Buf[i];
//					}
				}
				break;
				default:
				{
				
				}
			}
		}
		break;
		case 0xff06:
		{			
			for(i=0;i<j;i++)
			{
				switch(Cmd_Lth[i][0])
				{
				case 0x00:
				{
					//SET1_TPn(6);
					if(Cmd_Lth[i][1] == 7)
					{
						Par_Frame.SynWide		= Cmd_Lth[i][2];
						Par_Frame.SnoicWide 	= Cmd_Lth[i][3];
						Par_Frame.PluseWide 	= Cmd_Lth[i][4];
						Par_Frame.PulseChannel	= Cmd_Lth[i][5];
						Par_Frame.SnoicChannel	= Cmd_Lth[i][6];
						Par_Frame.SynChannel	= Cmd_Lth[i][7];
						Par_Frame.ShiftCnt      = Cmd_Lth[i][8];
					}
					//CLR_TPn(6);
				}
				break;
				case 0x01:
				{
					if(Cmd_Lth[i][1] == 3)
					{					
						Par_Syn.Frame_Lth	= Cmd_Lth[i][2];
						Par_Syn.Pre_Quiet	= Cmd_Lth[i][3];
						Par_Syn.Pre_Skew	= Cmd_Lth[i][4];
					}			
				}
				break;
				case 0x02:
				{
					if(Cmd_Lth[i][1] == 4)
					{					
						Par_Syn.NegLevel	= Cmd_Lth[i][2];
						Par_Syn.PostLevel	= Cmd_Lth[i][3];
						Par_Syn.Slope		= Cmd_Lth[i][4];
						Par_Syn.SynP_Wide	= Cmd_Lth[i][5];
					}			
				}
				break;			
				case 0x03:
				{
					if(Cmd_Lth[i][1] == 4)
					{					
						Par_Cnt.NegLevel	= Cmd_Lth[i][2];
						Par_Cnt.PostLevel	= Cmd_Lth[i][3];
						Par_Cnt.Slop		= Cmd_Lth[i][4];
						Par_Cnt.PulseWide	= Cmd_Lth[i][5];
					}							
				}
				break;
				default:
				{
				
				}		
				}
			}

		}
		break;
		case 0xff07:
		{
			for(i=0;i<j;i++)
			{
				for(d=0;d<Cmd_Lth[i][1];d++)
				{
					State_Tab[Cmd_Lth[i][0]][d]=Cmd_Lth[i][d+2];
				}
			}
						//开始解码程序   
			/*WrLineCount=0;			    
			Initial();
		    UPP->UPPCR &= ~(0x00000010);
		    UPPCHA_init();
		    UPP->UPID0 = (uint32_t)&ddr_buffer;  //add next DMA transfer(uint32_t)& (*(recva_buffer+(512*WrLineCount)))
			UPP->UPID1 = 0x40000400;   			   //100 lines 1024 bytes per line
			UPP->UPID2 = 0x00000400;   			   //1024 offset between lines		
		    UPP->UPPCR |= 0x08;
		    ReceiveStartFlag = 1; 
		    *(CS3_SET_BLKLTH) = 512;	//upp长度 
		    *(CS3_SET_BLKLTH) = 1;	 
		    usbcnt=0;
		    usbplusecnt = 0;
		    usbpluseflag=0;
		    sonicn=0;	
		    plusen=0;
		    sonicnflag =1;	*/	
		    //ReceiveStartFlag = 1;	
		}
		break;
		default:
		{
		
		}			
	}
}

//设置秒定时器，用于定时发送示波器数据到上位机
void OsiTimer(unsigned short OsiTime)
{
   // stop the timer, clear int stat, and clear timer value.
   CLRBIT(TMR1->TGCR, TIM34RS);
   TMR1->TCR = 0x00000000;
   SETBIT(TMR1->INTCTLSTAT, PRDINTSTAT34);
   TMR1->TIM34 = 0x00000000;

   TMR1->PRD34 = 2000000 * OsiTime;
     
   SETBIT(TMR1->TCR, ENAMODE34_CONT);
   SETBIT(TMR1->TGCR, TIM34RS);
   
}

//备用用作前置板的自动增益调整
void FAutoDGC(uint16_t *CheakData,uint16_t CurrentPos)
{
	
}

void InitParam()
{
	//c_DecodeParam.Syn_Lth = 700;
	//c_DecodeParam.Dec_Lth = 370;
	//c_DecodeParam.Slop    = 1000;
	//c_DecodeParam.Adjust  = 4;	
	
	//c_OsiParam.Sample_Lth = 512;
	//c_OsiParam.Sample_Grid = 1;
	c_OsiParam.OpenOsiFlag = 0;

}











