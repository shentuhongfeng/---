#ifndef REGVALDEF_H_
#define REGVALDEF_H_

// emifa nor pinmux defines.
#define PINMUX_EMIFA_NOR_REG_0      (5)
#define PINMUX_EMIFA_NOR_MASK_0     (0xFF000000)
#define PINMUX_EMIFA_NOR_VAL_0      (0x11000000)
#define PINMUX_EMIFA_NOR_REG_1      (6)
#define PINMUX_EMIFA_NOR_MASK_1     (0x0F00000F)
#define PINMUX_EMIFA_NOR_VAL_1      (0x11111111)
#define PINMUX_EMIFA_NOR_REG_2      (7)
#define PINMUX_EMIFA_NOR_MASK_2     (0xFFFFFFFF)
#define PINMUX_EMIFA_NOR_VAL_2      (0x11111111)
#define PINMUX_EMIFA_NOR_REG_3      (8)
#define PINMUX_EMIFA_NOR_MASK_3     (0xFFFFFFFF)
#define PINMUX_EMIFA_NOR_VAL_3      (0x11111111)
#define PINMUX_EMIFA_NOR_REG_4      (9)
#define PINMUX_EMIFA_NOR_MASK_4     (0xFFFFFFFF)
#define PINMUX_EMIFA_NOR_VAL_4      (0x11111111)
#define PINMUX_EMIFA_NOR_REG_5      (10)
#define PINMUX_EMIFA_NOR_MASK_5     (0xFFFFFFFF)
#define PINMUX_EMIFA_NOR_VAL_5      (0x11111111)
#define PINMUX_EMIFA_NOR_REG_6      (11)
#define PINMUX_EMIFA_NOR_MASK_6     (0xFFFFFFFF)
#define PINMUX_EMIFA_NOR_VAL_6      (0x11111111)
#define PINMUX_EMIFA_NOR_REG_7      (12)
#define PINMUX_EMIFA_NOR_MASK_7     (0xFFFFFFFF)
#define PINMUX_EMIFA_NOR_VAL_7      (0x11111111)
#define PINMUX_BANK16_REG      (16)
#define PINMUX_BANK16_MASK     (0xFF000000)
#define PINMUX_BANK16_VAL      (0x88000000)
#define PINMUX_BANK17_REG      (17)
#define PINMUX_BANK17_MASK     (0x000000FF)
#define PINMUX_BANK17_VAL      (0x00000088)
#define PINMUX_BANK18_REG      (18)
#define PINMUX_BANK18_MASK     (0xFFFFFFFF)
#define PINMUX_BANK18_VAL      (0x88888888)
#define PINMUX_BANK19_REG      (19)
#define PINMUX_BANK19_MASK     (0x0FFFFFFF)
#define PINMUX_BANK19_VAL      (0x08888888)

#define PINMUX_BANK2_REG      (2)
#define PINMUX_BANK2_MASK     (0xFFFFFFFF)
//#define PINMUX_BANK2_VAL      (0x88888888)
#define PINMUX_BANK2_VAL      (0x44444444)
#define PINMUX_BANK3_REG      (3)
#define PINMUX_BANK3_MASK     (0xFFFFFFFF)
#define PINMUX_BANK3_VAL      (0x22221111)
#define PINMUX_BANK4_REG      (4)
#define PINMUX_BANK4_MASK     (0xFFFFFFFF)
#define PINMUX_BANK4_VAL      (0x22222211)

#define PINMUX_BANK0_REG      (0)
#define PINMUX_BANK0_MASK     (0xFFFFFFFF)
#define PINMUX_BANK0_VAL      (0x88888888)

#define PINMUX_BANK1_REG      (1)
#define PINMUX_BANK1_MASK     (0xFFFFFFFF)
#define PINMUX_BANK1_VAL      (0x88888888)

//#define PINMUX_BANK13_REG      (13)
//#define PINMUX_BANK13_MASK     (0xFFFFFFFF)
//#define PINMUX_BANK13_VAL      (0x00000010)



#define SOC_EDMA3_NUM_DMACH                 32
#define SOC_EDMA3_NUM_QDMACH                8
#define SOC_EDMA3_NUM_PARAMSETS             128
#define SOC_EDMA3_NUM_EVQUE                 2
#define SOC_EDMA3_CHMAPEXIST                0
#define SOC_EDMA3_NUM_REGIONS               4
#define SOC_EDMA3_MEMPROTECT                0


//-----------------------------------------------------------------------------
// Global Variable Initializations
//-----------------------------------------------------------------------------
const uint32_t bitval_u32[32] =
{
   0x00000001, 0x00000002, 0x00000004, 0x00000008,
   0x00000010, 0x00000020, 0x00000040, 0x00000080,
   0x00000100, 0x00000200, 0x00000400, 0x00000800,
   0x00001000, 0x00002000, 0x00004000, 0x00008000,
   0x00010000, 0x00020000, 0x00040000, 0x00080000,
   0x00100000, 0x00200000, 0x00400000, 0x00800000,
   0x01000000, 0x02000000, 0x04000000, 0x08000000,
   0x10000000, 0x20000000, 0x40000000, 0x80000000
};

unsigned int SET_TPn[16]={1<<3 ,1<<4 ,1<<1 ,1<<9 ,
								1<<2 ,1<<0 ,0    ,0    ,
								1<<7 ,1<<6 ,1<<5 ,1<<11,
								1<<15,1<<12,1<<14,1<<13
								};


void INVERSE_TPn(char n)
{
	GPIO->GPIO_01.OUT_DATA01^=SET_TPn[n];
} 
void SET1_TPn(char n)
{
	GPIO->GPIO_01.OUT_DATA01|=SET_TPn[n];
}
void CLR_TPn(char n)
{
	GPIO->GPIO_01.OUT_DATA01&=~SET_TPn[n];
}


#endif /*REGVALDEF_H_*/
