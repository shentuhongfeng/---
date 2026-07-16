#include "C6748.h"
#include "Types.h"
#include "evmomapl138_psc.h"
#include "evmomapl138_sysconfig.h"
#include "evmomapl138_pll.h"
#include "evmomapl138_ddr.h"

static uint32_t init_psc(void);
static uint32_t init_clocks(void);

uint32_t C6748_init(void)
{
   uint32_t rtn = 0;
   rtn = init_psc();
   rtn |= init_clocks();
   
   if (rtn)
      return (ERR_INIT_FAIL);
   else
      return (ERR_NO_ERROR);
}

/****************************************************************************
 *初始化DDR2-800  MT47H64M16 – 8 Meg x 16 x 8 Banks  -25芯片的时序配置
****************************************************************************/
uint32_t init_ddr2(void)
{
   uint32_t rtn = 0;
   // unlock the system config registers and set the ddr 2x clock source.
   SYSCONFIG->KICKR[0] = KICK0R_UNLOCK;
   SYSCONFIG->KICKR[1] = KICK1R_UNLOCK;
   //0 Reserved. Write the default value when modifying this register
   CLRBIT(SYSCONFIG->CFGCHIP[3], CLK2XSRC);  
   //2、 enable DDR2/mDDR clock.
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_EMIF3A, PSC_ENABLE);  
   //3、 check if vtp calibration is enabled.
   if (CHKBIT(VTPIO_CTL, 0x00000040))
   {
      //vtp cal disabled, begin cal.
      //enable input buffer and vtp.
      SETBIT(VTPIO_CTL, 0x00004000);//Enable power down control by the PWRDNEN bit in the DDR PHY control register 1 (DRPYC1R)
      CLRBIT(VTPIO_CTL, 0x00000040);//Disable power down      
      //CLRBIT(VTPIO_CTL, 0x00000080);//Clear LOCK bit in VTPIO_CTL      
      // pulse clrz to init vtp cal.
      SETBIT(VTPIO_CTL, 0x00002000);//Set CLKRZ bit and wait at least 1 VTP clock cycle
      CLRBIT(VTPIO_CTL, 0x00002000);//Clear CLKRZ bit and wait at least 1 VTP clock cycle 
      SETBIT(VTPIO_CTL, 0x00002000);//Set CLKRZ bit.     
      // poll ready bit to wait for cal to complete.
      while (!CHKBIT(VTPIO_CTL, 0x00008000)) {}     
      // set lock and power save bits.
      SETBIT(VTPIO_CTL, 0x00000180);
   }
   // config ddr timing.
   // AL = tRCD (MIN) - 1 x tCK=(15ns-2.5ns)*150MHz=1.875=1  CL=3  RL=AL+CL=4
   DDR->DDRPHYCTL1 = 0x000000C4;//External strobe gating mode.  Receivers powered down when idle.    Read latency. 
   //解锁SDCR中部分域的修改操作BOOTUNLOCK 
   DDR->SDCR &= ((DDR->SDCR & 0xFF0FFFFF) | 0x00800000);
   //1024-word page requiring 10 column address bits
   //8 banks
   //CAS Latency = 3
   //16-bit bus width
   DDR->SDCR = 0x0893C632;
   //锁SDCR中部分的禁止修改操作位BOOTUNLOCK
   DDR->SDCR &= (~0x00800000);
   //解锁SDTIMR1和SDTIMR2两个寄存器可以被修改
   DDR->SDCR |=(0x00008000);
   //DDR2-400(-5E) T_RFC =19  T_RP=2  T_RCD=2  T_WR=2  T_RAS=5  T_RC=8  T_RRD=1  T_WTR=1  0x26922A09 
   //DEFAULT:DDR->SDTIMR1 = 0x20923A89
   ///DDR->SDTIMR1 = 0x6BFFB7A9;//DDR2-800 0x26923221
   DDR->SDTIMR1 = 0x26923221;
   //DEFAULT:DDR->SDTIMR2 = 0x0015C720;
   ///DDR->SDTIMR2 = 0x7C3A6563;//DDR2-800  0x4412c722
   DDR->SDTIMR2 = 0x4412c722;//对DDR2 800只有这个寄存器配置还是不太确定
   //锁SDTIMR1和SDTIMR2两个寄存器被修改
   DDR->SDCR &=(0xffff7fff);
   
   //DDR->SDCR2 = 0;//0x4 
   DDR->SDRCR = 0x00000492;  
   // set ddr2 to sync reset.
   SETBIT(DDR->SDRCR, 0xC0000000); 
   // sync reset the ddr clock.
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_EMIF3A, PSC_SYNCRESET);  
   // enable the clock.
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_EMIF3A, PSC_ENABLE);  
   // disable self refresh.
   CLRBIT(DDR->SDRCR, 0xC0000000);
   DDR->PBBPR = 0x10;
   if (rtn)
      return (ERR_INIT_FAIL);
   else
      return (ERR_NO_ERROR);
}


void EVMOMAPL138_pinmuxConfig(uint32_t in_reg, uint32_t in_mask, uint32_t in_val)
{
   // unlock the system config registers.
   SYSCONFIG->KICKR[0] = KICK0R_UNLOCK;
   SYSCONFIG->KICKR[1] = KICK1R_UNLOCK;
   
   // make sure the pinmux register is cleared for the mask bits before
   // setting the value.
   CLRBIT(SYSCONFIG->PINMUX[in_reg], in_mask);
   SETBIT(SYSCONFIG->PINMUX[in_reg], in_val);
   
   // lock the system config registers.
   SYSCONFIG->KICKR[0] = KICK0R_LOCK;
   SYSCONFIG->KICKR[1] = KICK1R_LOCK;
}


void EVMOMAPL138_lpscTransition(psc_regs_t *psc, uint32_t in_domain, uint8_t in_module, uint8_t in_next_state)
{
   // spin until existing transitions are done.
   while (CHKBIT(psc->PTSTAT, in_domain)) {}
   // if we are already in the requested state...just return.
   if (CHKBIT(psc->MDSTAT[in_module], MASK_STATE) == in_next_state)
   {
      return;
   }
   // setup the transition...clear the bits before setting the next state.
   CLRBIT(psc->MDCTL[in_module], NEXT);
   SETBIT(psc->MDCTL[in_module], in_next_state);
   // kick off the transition.
   SETBIT(psc->PTCMD, in_domain);
   // spin until transition is done.
   while (CHKBIT(psc->PTSTAT, in_domain)) {}
   while (CHKBIT(psc->MDSTAT[in_module], MASK_STATE) != in_next_state) {}
}



uint32_t init_psc(void)
{ 
   //EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_EDMA0CC, PSC_ENABLE);
   //EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_EDMA0TC, PSC_ENABLE);
   //EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_EDMA1TC, PSC_ENABLE);  
   EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_EMIFA, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_SPI0, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_MMCSD0, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_AINTC, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_UART0, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_SCR0, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_SCR1, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC0, DOMAIN0, LPSC_SCR2, PSC_ENABLE); 
   //EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_EDMA1CC, PSC_ENABLE); 
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_USB0, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_USB1, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_GPIO, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_HPI, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_EMAC, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_MCASP0, PSC_ENABLE);
   //EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_SATA, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_VPIF, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_SPI1, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_I2C1, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_UART1, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_UART2, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_MCBSP0, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_MCBSP1, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_LCDC, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_PWM, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_MMCSD1, PSC_ENABLE);
   EVMOMAPL138_lpscTransition(PSC1, DOMAIN0, LPSC_RPI, PSC_ENABLE);   
   return (ERR_NO_ERROR);
}

uint32_t init_clocks(void)
{
   uint32_t rtn;  
   //unlock the system config registers.
   SYSCONFIG->KICKR[0] = KICK0R_UNLOCK;
   SYSCONFIG->KICKR[1] = KICK1R_UNLOCK;  
   rtn = config_pll0(0,24,1,0,1,2,5);
   rtn |= config_pll1(24,1,0,1,2);
   //enable 4.5 divider PLL and set it as the EMIFA clock source.
   //SETBIT(SYSCONFIG->CFGCHIP[3], DIV4P5ENA | EMA_CLKSRC); 
   return (rtn);
}

/*****************************************************************************
 * clkmode:0选择旁路模式，外部时钟24MHz
 * pllm：增加时钟24×（pllm+1），即24×（24+1）=600MHz
 * postdiv：分频时钟600/（postdiv+1）=300MHz
 * plldiv1：PLL0_SYSCLK1=300MHz/（plldiv1+1）=300MHz
 * plldiv2：PLL0_SYSCLK2=300MHz/（plldiv2+1）=150MHz
 * plldiv3：PLL0_SYSCLK3=300MHz/（plldiv3+1）=100MHz
 * plldiv7：PLL0_SYSCLK7=300MHz/（plldiv7+1）=50MHz
 * 程序固定：PLL0_SYSCLK4=300MHz/(((plldiv1 + 1) * 4) - 1)=75MHz
*****************************************************************************/
uint32_t config_pll0(uint32_t clkmode, uint32_t pllm, uint32_t postdiv, uint32_t plldiv1, uint32_t plldiv2, uint32_t plldiv3, uint32_t plldiv7)
{
	uint32_t i; 
   	//unlock the system config registers.
  	SYSCONFIG->KICKR[0] = KICK0R_UNLOCK;
	SYSCONFIG->KICKR[1] = KICK1R_UNLOCK;
    //unlock pll regs.
    CLRBIT(SYSCONFIG->CFGCHIP[0], PLL0_MASTER_LOCK);
    //prepare to enable pll (PLLENSRC must be clear for PLLEN to have effect).
    CLRBIT(PLL0->PLLCTL, PLLENSRC);  
    //Use OSCIN for the PLL bypass clock.
    CLRBIT(PLL0->PLLCTL, EXTCLKSRC); 
    //switch to bypass mode...wait 4 cycles to ensure it switches properly.
    CLRBIT(PLL0->PLLCTL, PLLEN);
    for (i = 0; i < 4; i++) {}  
    //select clock mode (on-chip oscillator or external).
	CLRBIT(PLL0->PLLCTL, CLKMODE);
	SETBIT(PLL0->PLLCTL, (clkmode << CLKMODE_SHIFT));
	//reset the pll.
    CLRBIT(PLL0->PLLCTL, PLLRST); 
    //disable the pll...set disable bit.
    SETBIT(PLL0->PLLCTL, PLLDIS);  
    //PLL initialization sequence
    //----------------------------
    // power up the pll...clear power down bit.
    CLRBIT(PLL0->PLLCTL, PLLPWRDN);   
    //enable the pll...clear disable bit.
    CLRBIT(PLL0->PLLCTL, PLLDIS);
    /*PLL stabilisation time- take out this step , not required here when PLL in bypassmode*/
    for(i = 0; i < PLL_STABILIZATION_TIME; i++) {;}  
    //program the required multiplier value.
    PLL0->PLLM = pllm; 
    //program postdiv ratio.
    PLL0->POSTDIV = DIV_ENABLE | postdiv;  
    //spin until all transitions are complete.
    while (CHKBIT(PLL0->PLLSTAT, GOSTAT)) {} 
    //program the divisors.
    PLL0->PLLDIV1 = DIV_ENABLE | plldiv1;
    PLL0->PLLDIV2 = DIV_ENABLE | plldiv2;
    PLL0->PLLDIV3 = DIV_ENABLE | plldiv3;
    PLL0->PLLDIV4 = DIV_ENABLE | (((plldiv1 + 1) * 4) - 1);//
    PLL0->PLLDIV6 = DIV_ENABLE | plldiv1;
    PLL0->PLLDIV7 = DIV_ENABLE | plldiv7; 
    //kick off the transitions and spin until they are complete.
    SETBIT(PLL0->PLLCMD, GOSET);
    while (CHKBIT(PLL0->PLLSTAT, GOSTAT)) {} 
    /*Wait for PLL to reset properly. See PLL spec for PLL reset time - This step is not required here -step11*/
    for(i = 0; i < PLL_RESET_TIME_CNT; i++) {;}   /*128 MXI Cycles*/ 
    //bring pll out of reset and wait for pll to lock.
    SETBIT(PLL0->PLLCTL, PLLRST);
    for (i = 0; i < PLL_LOCK_CYCLES; i++) {}
    //exit bypass mode.
    SETBIT(PLL0->PLLCTL, PLLEN);  
    //lock pll regs.
    SETBIT(SYSCONFIG->CFGCHIP[0], PLL0_MASTER_LOCK);
    return (ERR_NO_ERROR);
}

/*****************************************************************************
 * pllm：增加时钟24×（pllm+1），即24×（24+1）=600MHz
 * postdiv：分频时钟600/（postdiv+1）=300MHz
 * plldiv1：PLL1_SYSCLK1=300MHz/（plldiv1+1）=300MHz
 * plldiv2：PLL1_SYSCLK2=300MHz/（plldiv2+1）=150MHz
 * plldiv3：PLL1_SYSCLK3=300MHz/（plldiv3+1）=100MHz
*****************************************************************************/
uint32_t config_pll1(uint32_t pllm, uint32_t postdiv, uint32_t plldiv1, uint32_t plldiv2, uint32_t plldiv3)
{
   uint32_t i;  
   //unlock the system config registers.
   SYSCONFIG->KICKR[0] = KICK0R_UNLOCK;
   SYSCONFIG->KICKR[1] = KICK1R_UNLOCK; 
   //unlock pll regs.
   CLRBIT(SYSCONFIG->CFGCHIP[3], PLL1_MASTER_LOCK);   
   //prepare to enable pll (PLLENSRC must be clear for PLLEN to have effect).
   CLRBIT(PLL1->PLLCTL, PLLENSRC);
   CLRBIT(PLL1->PLLCTL, EXTCLKSRC);  
   //switch to bypass mode...wait 4 cycles to ensure it switches properly.
   CLRBIT(PLL1->PLLCTL, PLLEN);
   for (i = 0; i < 4; i++) {}  
   //reset the pll.
   CLRBIT(PLL1->PLLCTL, PLLRST); 
   //disable the pll...set disable bit.
   SETBIT(PLL1->PLLCTL, PLLDIS); 
   //PLL initialization sequence
   //----------------------------
   //power up the pll...clear power down bit.
   CLRBIT(PLL1->PLLCTL, PLLPWRDN); 
   //enable the pll...clear disable bit.
   CLRBIT(PLL1->PLLCTL, PLLDIS);  
   /*PLL stabilisation time- take out this step , not required here when PLL in bypassmode*/
   for(i = 0; i < PLL_STABILIZATION_TIME; i++) {;}  
   //program the required multiplier value.
   PLL1->PLLM = pllm; 
   //program postdiv ratio.
   PLL1->POSTDIV = DIV_ENABLE | postdiv;
   //spin until all transitions are complete.
   while (CHKBIT(PLL1->PLLSTAT, GOSTAT)) {} 
   //program the divisors.
   PLL1->PLLDIV1 = DIV_ENABLE | plldiv1;
   PLL1->PLLDIV2 = DIV_ENABLE | plldiv2;
   PLL1->PLLDIV3 = DIV_ENABLE | plldiv3;   
   //kick off the transitions and spin until they are complete.
   SETBIT(PLL1->PLLCMD, GOSET);
   while (CHKBIT(PLL1->PLLSTAT, GOSTAT)) {}  
   /*Wait for PLL to reset properly. See PLL spec for PLL reset time - This step is not required here -step11*/
   for(i = 0; i < PLL_RESET_TIME_CNT; i++) {;}   
   //bring pll out of reset and wait for pll to lock.
   SETBIT(PLL1->PLLCTL, PLLRST);
   for (i = 0; i < PLL_LOCK_CYCLES; i++) {}  
   //exit bypass mode.
   SETBIT(PLL1->PLLCTL, PLLEN);  
   //lock pll regs.
   SETBIT(SYSCONFIG->CFGCHIP[3], PLL1_MASTER_LOCK);  
   return (ERR_NO_ERROR);
}
















