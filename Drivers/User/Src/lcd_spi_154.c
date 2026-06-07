/***
	*************************************************************************************************
	*	@file  	main.c
	*	@version V1.0
	*
   *************************************************************************************************
   *  @description
	*
	* + 1.54寸液晶模块（型号：SPI154M1-240*240）
	*
	*鹿小班
	*
>>>>> 重要说明：
	*
	*  1.屏幕配置为16位RGB565格式
	*  2.SPI通信速度为60M
   *
>>>>> 其他说明：
	*
	*	1. 中文字库使用的是小字库，即用到了对应的汉字再去取模，用户可以根据需求自行增添或删减
	*	2. 各个函数的功能和使用可以参考函数的说明
	*
	*********************************************************************************************************************************************************************************************鹿小班*****
***/

#include "lcd_spi_154.h"
#define debug 0
#define LCD_DBG(...) \
	do               \
	{                \
	} while (0)
SPI_HandleTypeDef hSPI4; // SPI_HandleTypeDef 结构体变量

#define LCD_SPI hSPI4 // SPI局部宏，方便修改和移植

static pFONT *LCD_AsciiFonts; // 英文字体，ASCII字符集
static pFONT *LCD_CHFonts;	  // 中文字体（同时也包含英文字体）
static uint8_t LCD_SPI_DataSize = 8;

// 因为这类SPI的屏幕，每次更新显示时，需要先配置坐标区域、再写显存，
// 在显示字符时，如果是一个个点去写坐标写显存，会非常慢，
// 因此开辟一片缓冲区，先将需要显示的数据写进缓冲区，最后再批量写入显存。
// 用户可以根据实际情况去修改此处缓冲区的大小，
// 例如，用户需要显示32*32的汉字时，需要的大小为 32*32*2 = 2048 字节（每个像素点占2字节）
uint16_t LCD_Buff[1024]; // LCD缓冲区，16位宽（每个像素点占2字节）

struct // LCD相关参数结构体
{
	uint32_t Color;		  //	LCD当前画笔颜色
	uint32_t BackColor;	  //	背景色
	uint8_t ShowNum_Mode; // 数字显示模式
	uint8_t Direction;	  //	显示方向
	uint16_t Width;		  // 屏幕像素长度
	uint16_t Height;	  // 屏幕像素宽度
	uint8_t X_Offset;	  // X坐标偏移，用于设置屏幕控制器的显存写入方式
	uint8_t Y_Offset;	  // Y坐标偏移，用于设置屏幕控制器的显存写入方式
} LCD;

// 该函数修改于HAL的SPI库函数，专为 LCD_Clear() 清屏函数修改，
// 目的是为了SPI传输数据不限数据长度的写入
HAL_StatusTypeDef LCD_SPI_Transmit(SPI_HandleTypeDef *hspi, uint16_t pData, uint32_t Size);
HAL_StatusTypeDef LCD_SPI_TransmitBuffer(SPI_HandleTypeDef *hspi, uint16_t *pData, uint32_t Size);
static void LCD_SetSPIDataSize(uint8_t data_size);
static uint16_t LCD_ColorTo565(uint32_t Color);
typedef struct
{
	uint8_t cmd;
	const uint8_t *data;
	uint8_t len;
} LCD_InitCmd;
static void LCD_WriteCommandWithData(uint8_t cmd, const uint8_t *data, uint8_t len);
static void LCD_SetAddressBegin(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2);
static void LCD_WriteData16Stream(const uint16_t *data, uint32_t count);

static void LCD_SetSPIDataSize(uint8_t data_size)
{
	if (LCD_SPI_DataSize == data_size)
	{
		return;
	}

	LCD_SPI.Init.DataSize = (data_size == 16) ? SPI_DATASIZE_16BIT : SPI_DATASIZE_8BIT;
	HAL_SPI_Init(&LCD_SPI);
	LCD_SPI_DataSize = data_size;
}

static uint16_t LCD_ColorTo565(uint32_t Color)
{
	uint16_t Red_Value = 0, Green_Value = 0, Blue_Value = 0;

	Red_Value = (uint16_t)((Color & 0x00F80000) >> 8);
	Green_Value = (uint16_t)((Color & 0x0000FC00) >> 5);
	Blue_Value = (uint16_t)((Color & 0x000000F8) >> 3);

	return (uint16_t)(Red_Value | Green_Value | Blue_Value);
}

static void LCD_WriteCommandWithData(uint8_t cmd, const uint8_t *data, uint8_t len)
{
	LCD_CS_LOW;
	LCD_DC_Command;
	HAL_SPI_Transmit(&LCD_SPI, &cmd, 1, 20);
	if ((data != NULL) && (len > 0))
	{
		LCD_DC_Data;
		HAL_SPI_Transmit(&LCD_SPI, (uint8_t *)data, len, 20);
	}
	LCD_CS_HIGH;
}

static void LCD_SetAddressBegin(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
	uint8_t address_data[4];

	LCD_CS_LOW;
	LCD_DC_Command;
	address_data[0] = 0x2A;
	HAL_SPI_Transmit(&LCD_SPI, address_data, 1, 20);
	LCD_DC_Data;
	address_data[0] = (uint8_t)((x1 + LCD.X_Offset) >> 8);
	address_data[1] = (uint8_t)(x1 + LCD.X_Offset);
	address_data[2] = (uint8_t)((x2 + LCD.X_Offset) >> 8);
	address_data[3] = (uint8_t)(x2 + LCD.X_Offset);
	HAL_SPI_Transmit(&LCD_SPI, address_data, 4, 20);

	LCD_DC_Command;
	address_data[0] = 0x2B;
	HAL_SPI_Transmit(&LCD_SPI, address_data, 1, 20);
	LCD_DC_Data;
	address_data[0] = (uint8_t)((y1 + LCD.Y_Offset) >> 8);
	address_data[1] = (uint8_t)(y1 + LCD.Y_Offset);
	address_data[2] = (uint8_t)((y2 + LCD.Y_Offset) >> 8);
	address_data[3] = (uint8_t)(y2 + LCD.Y_Offset);
	HAL_SPI_Transmit(&LCD_SPI, address_data, 4, 20);

	LCD_DC_Command;
	address_data[0] = 0x2C;
	HAL_SPI_Transmit(&LCD_SPI, address_data, 1, 20);
	LCD_DC_Data;
}

static void LCD_WriteData16Stream(const uint16_t *data, uint32_t count)
{
	uint8_t data8[64];
	uint32_t remain = count;
	uint32_t offset = 0;
	uint32_t i;
	uint32_t once;

	while (remain > 0)
	{
		once = (remain > (sizeof(data8) / 2)) ? (sizeof(data8) / 2) : remain;
		for (i = 0; i < once; i++)
		{
			data8[i * 2] = (uint8_t)(data[offset + i] >> 8);
			data8[i * 2 + 1] = (uint8_t)data[offset + i];
		}
		HAL_SPI_Transmit(&LCD_SPI, data8, once * 2, 20);
		offset += once;
		remain -= once;
	}
}

/****************************************************************************************************************************************
 *	函 数 名:	HAL_SPI_MspInit
 *	入口参数:	hspi - SPI_HandleTypeDef定义的变量，即表示定义的 SPI 句柄
 *	函数功能:	初始化 SPI 引脚
 ****************************************************************************************************************************************/

void HAL_SPI_MspInit(SPI_HandleTypeDef *hspi)
{
	GPIO_InitTypeDef GPIO_InitStruct = {0};
	if (hspi->Instance == SPI4)
	{
		__HAL_RCC_SPI4_CLK_ENABLE(); // 使能SPI4时钟

		__HAL_RCC_GPIOE_CLK_ENABLE(); // 使能 SPI4 GPIO
		__HAL_RCC_GPIOD_CLK_ENABLE();

		GPIO_LDC_Backlight_CLK_ENABLE; // 使能 背光        引脚时钟
		GPIO_LDC_DC_CLK_ENABLE;		   // 使能 数据指令选择 引脚时钟
		GPIO_LDC_CS_CLK_ENABLE;		   // 使能 片选        引脚时钟

		/******************************************************
				PE11     ------> LCD_CS，使用软件片选
				PE12     ------> SPI4_SCK
				PE14     ------> SPI4_MOSI

			  PD15     ------> 背光  引脚
			  PE15     ------> 数据指令选择 引脚
		*******************************************************/

		// 初始化 SCK、MOSI 引脚
		GPIO_InitStruct.Pin = GPIO_PIN_12 | GPIO_PIN_14;   // SCK、MOSI引脚
		GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;			   // 复用推挽输出
		GPIO_InitStruct.Pull = GPIO_NOPULL;				   // 无上下拉
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH; // 最高速度等级
		GPIO_InitStruct.Alternate = GPIO_AF5_SPI4;		   // 复用到SPI4，复用线5
		HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

		// 初始化 片选 引脚
		GPIO_InitStruct.Pin = LCD_CS_PIN;
		GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
		GPIO_InitStruct.Pull = GPIO_NOPULL;
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
		HAL_GPIO_Init(LCD_CS_PORT, &GPIO_InitStruct);
		LCD_CS_HIGH;

		// 初始化 背光 引脚
		GPIO_InitStruct.Pin = LCD_Backlight_PIN;			 // 背光 引脚
		GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;			 // 推挽输出模式
		GPIO_InitStruct.Pull = GPIO_NOPULL;					 // 无上下拉
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;		 // 速度等级低
		HAL_GPIO_Init(LCD_Backlight_PORT, &GPIO_InitStruct); // 初始化

		// 初始化 数据指令选择 引脚
		GPIO_InitStruct.Pin = LCD_DC_PIN;			  // 数据指令选择 引脚
		GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;	  // 推挽输出模式
		GPIO_InitStruct.Pull = GPIO_NOPULL;			  // 无上下拉
		GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;  // 速度等级低
		HAL_GPIO_Init(LCD_DC_PORT, &GPIO_InitStruct); // 初始化
	}
}

/****************************************************************************************************************************************
 *	函 数 名:	MX_SPI4_Init
 *	函数功能:	初始化SPI配置
 *	说    明:使用软件片选
 ****************************************************************************************************************************************/

void MX_SPI4_Init(void)
{
	LCD_SPI.Instance = SPI4;							  //	使用SPI4
	LCD_SPI.Init.Mode = SPI_MODE_MASTER;				  //	主机模式
	LCD_SPI.Init.Direction = SPI_DIRECTION_2LINES_TXONLY; //	仅发送模式
	LCD_SPI.Init.DataSize = SPI_DATASIZE_8BIT;			  //	8位数据宽度
	LCD_SPI.Init.CLKPolarity = SPI_POLARITY_LOW;		  //	CLK空闲时保持低电平
	LCD_SPI.Init.CLKPhase = SPI_PHASE_1EDGE;			  //	数据在CLK第一个边沿有效
	LCD_SPI.Init.NSS = SPI_NSS_SOFT;					  //	使用软件片选

	// SPI的内核时钟设置为120M，再经过2分频得到 60M 的SCK驱动时钟
	LCD_SPI.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_2;

	LCD_SPI.Init.FirstBit = SPI_FIRSTBIT_MSB;										   //	高位在先
	LCD_SPI.Init.TIMode = SPI_TIMODE_DISABLE;										   //	禁止TI模式
	LCD_SPI.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;						   //	禁止CRC
	LCD_SPI.Init.CRCPolynomial = 0x0;												   // CRC校验项，这里用不到
	LCD_SPI.Init.NSSPMode = SPI_NSS_PULSE_DISABLE;									   //	关闭片选脉冲模式
	LCD_SPI.Init.NSSPolarity = SPI_NSS_POLARITY_LOW;								   //	片选低电平有效
	LCD_SPI.Init.FifoThreshold = SPI_FIFO_THRESHOLD_02DATA;							   //	FIFO阈值
	LCD_SPI.Init.TxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN; // 发送端CRC初始化模式，这里用不到
	LCD_SPI.Init.RxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN; // 接收端CRC初始化模式，这里用不到
	LCD_SPI.Init.MasterSSIdleness = SPI_MASTER_SS_IDLENESS_00CYCLE;					   // 额外延迟周期为0
	LCD_SPI.Init.MasterInterDataIdleness = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;	   // 主机模式下，两个数据帧之间的延迟周期
	LCD_SPI.Init.MasterReceiverAutoSusp = SPI_MASTER_RX_AUTOSUSP_DISABLE;			   // 禁止自动接收管理
	LCD_SPI.Init.MasterKeepIOState = SPI_MASTER_KEEP_IO_STATE_DISABLE;				   //	主机模式下，禁止SPI保持当前引脚状态
	LCD_SPI.Init.IOSwap = SPI_IO_SWAP_DISABLE;										   // 不交换MOSI和MISO

	HAL_SPI_Init(&LCD_SPI);
	LCD_SPI_DataSize = 8;
}

/****************************************************************************************************************************************
 *	函 数 名: LCD_WriteCommand
 *
 *	入口参数: lcd_command - 需要写入的控制指令
 *
 *	函数功能: 用于向屏幕控制器写入指令
 *
 ****************************************************************************************************************************************/

void LCD_WriteCommand(uint8_t lcd_command)
{
	LCD_CS_LOW;
	LCD_DC_Command;									 // 数据指令选择 引脚输出低电平，代表本次传输 指令
	HAL_SPI_Transmit(&LCD_SPI, &lcd_command, 1, 20); // 启动SPI传输
	LCD_CS_HIGH;
}

/****************************************************************************************************************************************
 *	函 数 名: LCD_WriteData_8bit
 *
 *	入口参数: lcd_data - 需要写入的数据，8位
 *
 *	函数功能: 写入8位数据
 *
 ****************************************************************************************************************************************/

void LCD_WriteData_8bit(uint8_t lcd_data)
{
	LCD_CS_LOW;
	LCD_DC_Data;								  // 数据指令选择 引脚输出高电平，代表本次传输 数据
	HAL_SPI_Transmit(&LCD_SPI, &lcd_data, 1, 20); // 启动SPI传输
	LCD_CS_HIGH;
}

/****************************************************************************************************************************************
 *	函 数 名: LCD_WriteData_16bit
 *
 *	入口参数: lcd_data - 需要写入的数据，16位
 *
 *	函数功能: 写入16位数据
 *
 ****************************************************************************************************************************************/

void LCD_WriteData_16bit(uint16_t lcd_data)
{
	LCD_Buff[0] = lcd_data;
	LCD_SetAddressBegin(0, 0, 0, 0);
	LCD_WriteData16Stream(LCD_Buff, 1);
}

/****************************************************************************************************************************************
 *	函 数 名: LCD_WriteBuff
 *
 *	入口参数: DataBuff - 数据区，DataSize - 数据长度
 *
 *	函数功能: 批量写入数据到屏幕
 ****************************************************************************************************************************************/

void LCD_WriteBuff(uint16_t *DataBuff, uint16_t DataSize)
{
	LCD_WriteData16Stream(DataBuff, DataSize);
	LCD_CS_HIGH;
}

/****************************************************************************************************************************************
 *	函 数 名: SPI_LCD_Init
 *	函数功能: 初始化 SPI 以及屏幕控制器参数
 ****************************************************************************************************************************************/

void SPI_LCD_Init(void)
{
	static const uint8_t init_36[] = {0x00};
	static const uint8_t init_3A[] = {0x55};
	static const uint8_t init_B2[] = {0x0C, 0x0C, 0x00, 0x33, 0x33};
	static const uint8_t init_B7[] = {0x35};
	static const uint8_t init_BB[] = {0x32};
	static const uint8_t init_C0[] = {0x2C};
	static const uint8_t init_C2[] = {0x01};
	static const uint8_t init_C3[] = {0x12};
	static const uint8_t init_C4[] = {0x20};
	static const uint8_t init_C6[] = {0x0F};
	static const uint8_t init_D0[] = {0xA4, 0xA1};
	static const uint8_t init_E0[] = {0xD0, 0x04, 0x0D, 0x11, 0x13, 0x2B, 0x3F, 0x54, 0x4C, 0x18, 0x0D, 0x0B, 0x1F, 0x23};
	static const uint8_t init_E1[] = {0xD0, 0x04, 0x0C, 0x11, 0x13, 0x2C, 0x3F, 0x44, 0x51, 0x2F, 0x1F, 0x1F, 0x20, 0x23};
	static const LCD_InitCmd init_table[] = {
		{0x36, init_36, sizeof(init_36)},
		{0x3A, init_3A, sizeof(init_3A)},
		{0xB2, init_B2, sizeof(init_B2)},
		{0xB7, init_B7, sizeof(init_B7)},
		{0xBB, init_BB, sizeof(init_BB)},
		{0xC0, init_C0, sizeof(init_C0)},
		{0xC2, init_C2, sizeof(init_C2)},
		{0xC3, init_C3, sizeof(init_C3)},
		{0xC4, init_C4, sizeof(init_C4)},
		{0xC6, init_C6, sizeof(init_C6)},
		{0xD0, init_D0, sizeof(init_D0)},
		{0xE0, init_E0, sizeof(init_E0)},
		{0xE1, init_E1, sizeof(init_E1)},
	};
	uint32_t i;

	LCD_DBG("[LCD] init enter\r\n");
	MX_SPI4_Init();
	LCD_DBG("[LCD] spi init ok\r\n");

	HAL_Delay(120);
	for (i = 0; i < (sizeof(init_table) / sizeof(init_table[0])); i++)
	{
		LCD_WriteCommandWithData(init_table[i].cmd, init_table[i].data, init_table[i].len);
	}
	LCD_WriteCommandWithData(0x21, NULL, 0);
	LCD_WriteCommandWithData(0x11, NULL, 0);
	HAL_Delay(120);
	LCD_WriteCommandWithData(0x29, NULL, 0);

	LCD_SetDirection(Direction_V);
	LCD_SetBackColor(LCD_BLACK);
	LCD_SetColor(LCD_WHITE);
	LCD_SetTextFont(&CH_Font24);
	LCD_ShowNumMode(Fill_Zero);
	LCD_Backlight_ON;
}

void LCD_SetAddress(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
	LCD_SetAddressBegin(x1, y1, x2, y2);
	LCD_CS_HIGH;
}

void LCD_SetColor(uint32_t Color)
{
	LCD.Color = LCD_ColorTo565(Color);
}

void LCD_SetBackColor(uint32_t Color)
{
	LCD.BackColor = LCD_ColorTo565(Color);
}

void LCD_SetDirection(uint8_t direction)
{
	LCD.Direction = direction;

	if (direction == Direction_H)
	{
		LCD_WriteCommand(0x36);
		LCD_WriteData_8bit(0x70);
		LCD.X_Offset = 0;
		LCD.Y_Offset = 0;
		LCD.Width = LCD_Height;
		LCD.Height = LCD_Width;
	}
	else if (direction == Direction_V)
	{
		LCD_WriteCommand(0x36);
		LCD_WriteData_8bit(0x00);
		LCD.X_Offset = 0;
		LCD.Y_Offset = 0;
		LCD.Width = LCD_Width;
		LCD.Height = LCD_Height;
	}
	else if (direction == Direction_H_Flip)
	{
		LCD_WriteCommand(0x36);
		LCD_WriteData_8bit(0xA0);
		LCD.X_Offset = 80;
		LCD.Y_Offset = 0;
		LCD.Width = LCD_Height;
		LCD.Height = LCD_Width;
	}
	else if (direction == Direction_V_Flip)
	{
		LCD_WriteCommand(0x36);
		LCD_WriteData_8bit(0xC0);
		LCD.X_Offset = 0;
		LCD.Y_Offset = 80;
		LCD.Width = LCD_Width;
		LCD.Height = LCD_Height;
	}
}

void LCD_SetAsciiFont(pFONT *Asciifonts)
{
	LCD_AsciiFonts = Asciifonts;
}

void LCD_Clear(void)
{
	uint32_t total = (uint32_t)LCD.Width * LCD.Height;
	uint32_t remain = total;
	uint16_t chunk = (uint16_t)(sizeof(LCD_Buff) / sizeof(LCD_Buff[0]));
	uint16_t i;

	LCD_DBG("[LCD] LCD_Clear enter %u x %u\r\n", LCD.Width, LCD.Height);
	for (i = 0; i < chunk; i++)
	{
		LCD_Buff[i] = (uint16_t)LCD.BackColor;
	}

	LCD_SetAddressBegin(0, 0, LCD.Width - 1, LCD.Height - 1);
	while (remain > 0)
	{
		uint16_t once = (remain > chunk) ? chunk : (uint16_t)remain;
		LCD_WriteData16Stream(LCD_Buff, once);
		remain -= once;
	}
	LCD_CS_HIGH;
	LCD_DBG("[LCD] LCD_Clear exit\r\n");
}

void LCD_ClearRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
	uint32_t total = (uint32_t)width * height;
	uint32_t remain = total;
	uint16_t chunk = (uint16_t)(sizeof(LCD_Buff) / sizeof(LCD_Buff[0]));
	uint16_t i;

	for (i = 0; i < chunk; i++)
	{
		LCD_Buff[i] = (uint16_t)LCD.BackColor;
	}

	LCD_SetAddressBegin(x, y, x + width - 1, y + height - 1);
	while (remain > 0)
	{
		uint16_t once = (remain > chunk) ? chunk : (uint16_t)remain;
		LCD_WriteData16Stream(LCD_Buff, once);
		remain -= once;
	}
	LCD_CS_HIGH;
}

void LCD_DrawPoint(uint16_t x, uint16_t y, uint32_t color)
{
	uint16_t Color_565 = LCD_ColorTo565(color);

	LCD_Buff[0] = Color_565;
	LCD_SetAddressBegin(x, y, x, y);
	LCD_WriteBuff(LCD_Buff, 1);
}

void LCD_DisplayChar(uint16_t x, uint16_t y, uint8_t c)
{
	uint16_t index = 0, counter = 0, i = 0, w = 0;
	uint8_t disChar;

	c = c - 32;

	for (index = 0; index < LCD_AsciiFonts->Sizes; index++)
	{
		disChar = LCD_AsciiFonts->pTable[c * LCD_AsciiFonts->Sizes + index];
		for (counter = 0; counter < 8; counter++)
		{
			if (disChar & 0x01)
			{
				LCD_Buff[i] = LCD.Color;
			}
			else
			{
				LCD_Buff[i] = LCD.BackColor;
			}
			disChar >>= 1;
			i++;
			w++;
			if (w == LCD_AsciiFonts->Width)
			{
				w = 0;
				break;
			}
		}
	}
	LCD_SetAddressBegin(x, y, x + LCD_AsciiFonts->Width - 1, y + LCD_AsciiFonts->Height - 1);
	LCD_WriteBuff(LCD_Buff, LCD_AsciiFonts->Width * LCD_AsciiFonts->Height);
}

void LCD_DisplayString(uint16_t x, uint16_t y, char *p)
{
	while (*p != '\0')
	{
		LCD_DisplayChar(x, y, *p);
		x += LCD_AsciiFonts->Width;
		p++;
	}
}

void LCD_SetTextFont(pFONT *fonts)
{
	LCD_CHFonts = fonts;
	LCD_SetAsciiFont(fonts);
}

void LCD_DisplayChinese(uint16_t x, uint16_t y, char *pText)
{
	uint16_t index = 0, counter = 0, i = 0, w = 0;
	uint8_t disChar;
	uint16_t addr;

	for (addr = 0; addr < LCD_CHFonts->Table_Rows; addr++)
	{
		if ((LCD_CHFonts->pTable[addr * LCD_CHFonts->Sizes] == (uint8_t)pText[0]) &&
			(LCD_CHFonts->pTable[addr * LCD_CHFonts->Sizes + 1] == (uint8_t)pText[1]))
		{
			break;
		}
	}

	for (index = 2; index < LCD_CHFonts->Sizes; index++)
	{
		disChar = LCD_CHFonts->pTable[addr * LCD_CHFonts->Sizes + index];
		for (counter = 0; counter < 8; counter++)
		{
			if (disChar & 0x80)
			{
				LCD_Buff[i] = LCD.Color;
			}
			else
			{
				LCD_Buff[i] = LCD.BackColor;
			}
			disChar <<= 1;
			i++;
			w++;
			if (w == LCD_CHFonts->Width)
			{
				w = 0;
				break;
			}
		}
	}
	LCD_SetAddress(x, y, x + LCD_CHFonts->Width - 1, y + LCD_CHFonts->Height - 1);
	LCD_WriteBuff(LCD_Buff, LCD_CHFonts->Width * LCD_CHFonts->Height);
}

void LCD_DisplayText(uint16_t x, uint16_t y, char *pText)
{
	while (*pText != '\0')
	{
		if (*pText <= 0x7F)
		{
			LCD_DisplayChar(x, y, *pText);
			x += LCD_AsciiFonts->Width;
			pText++;
		}
		else
		{
			LCD_DisplayChinese(x, y, pText);
			x += LCD_CHFonts->Width;
			pText += 2;
		}
	}
}

void LCD_ShowNumMode(uint8_t mode)
{
	LCD.ShowNum_Mode = mode;
}

void LCD_DisplayNumber(uint16_t x, uint16_t y, int32_t number, uint8_t len)
{
	char buf[16];
	if (LCD.ShowNum_Mode == Fill_Zero)
	{
		snprintf(buf, sizeof(buf), "%0*ld", len, (long)number);
	}
	else
	{
		snprintf(buf, sizeof(buf), "%*ld", len, (long)number);
	}
	LCD_DisplayString(x, y, buf);
}

void LCD_DisplayDecimals(uint16_t x, uint16_t y, double number, uint8_t len, uint8_t decs)
{
	char format[12];
	char buf[24];
	snprintf(format, sizeof(format), "%%%s%d.%df", LCD.ShowNum_Mode == Fill_Zero ? "0" : "", len, decs);
	snprintf(buf, sizeof(buf), format, number);
	LCD_DisplayString(x, y, buf);
}

void LCD_DrawLine(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
	int dx = (x2 >= x1) ? (x2 - x1) : (x1 - x2);
	int sx = (x1 < x2) ? 1 : -1;
	int dy = -((y2 >= y1) ? (y2 - y1) : (y1 - y2));
	int sy = (y1 < y2) ? 1 : -1;
	int err = dx + dy;
	int e2;

	while (1)
	{
		LCD_DrawPoint(x1, y1, LCD.Color);
		if ((x1 == x2) && (y1 == y2))
		{
			break;
		}
		e2 = 2 * err;
		if (e2 >= dy)
		{
			err += dy;
			x1 += sx;
		}
		if (e2 <= dx)
		{
			err += dx;
			y1 += sy;
		}
	}
}

void LCD_DrawLine_V(uint16_t x, uint16_t y, uint16_t height)
{
	LCD_FillRect(x, y, 1, height);
}

void LCD_DrawLine_H(uint16_t x, uint16_t y, uint16_t width)
{
	LCD_FillRect(x, y, width, 1);
}

void LCD_DrawRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
	LCD_DrawLine_H(x, y, width);
	LCD_DrawLine_H(x, y + height - 1, width);
	LCD_DrawLine_V(x, y, height);
	LCD_DrawLine_V(x + width - 1, y, height);
}

void LCD_DrawCircle(uint16_t x, uint16_t y, uint16_t r)
{
	int x0 = 0;
	int y0 = r;
	int d = 3 - 2 * r;

	while (x0 <= y0)
	{
		LCD_DrawPoint(x + x0, y + y0, LCD.Color);
		LCD_DrawPoint(x - x0, y + y0, LCD.Color);
		LCD_DrawPoint(x + x0, y - y0, LCD.Color);
		LCD_DrawPoint(x - x0, y - y0, LCD.Color);
		LCD_DrawPoint(x + y0, y + x0, LCD.Color);
		LCD_DrawPoint(x - y0, y + x0, LCD.Color);
		LCD_DrawPoint(x + y0, y - x0, LCD.Color);
		LCD_DrawPoint(x - y0, y - x0, LCD.Color);
		if (d < 0)
		{
			d += 4 * x0 + 6;
		}
		else
		{
			d += 4 * (x0 - y0) + 10;
			y0--;
		}
		x0++;
	}
}

void LCD_DrawEllipse(int x, int y, int r1, int r2)
{
	int angle;
	for (angle = 0; angle < 360; angle++)
	{
		double rad = angle * 3.1415926 / 180.0;
		int px = x + (int)(r1 * cos(rad));
		int py = y + (int)(r2 * sin(rad));
		LCD_DrawPoint((uint16_t)px, (uint16_t)py, LCD.Color);
	}
}

void LCD_FillRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
	uint32_t total = (uint32_t)width * height;
	uint32_t remain = total;
	uint16_t chunk = (uint16_t)(sizeof(LCD_Buff) / sizeof(LCD_Buff[0]));
	uint16_t i;

	LCD_DBG("[LCD] LCD_FillRect enter %u,%u %u x %u\r\n", x, y, width, height);
	for (i = 0; i < chunk; i++)
	{
		LCD_Buff[i] = (uint16_t)LCD.Color;
	}

	LCD_SetAddressBegin(x, y, x + width - 1, y + height - 1);
	while (remain > 0)
	{
		uint16_t once = (remain > chunk) ? chunk : (uint16_t)remain;
		LCD_WriteData16Stream(LCD_Buff, once);
		remain -= once;
	}
	LCD_CS_HIGH;
	LCD_DBG("[LCD] LCD_FillRect exit\r\n");
}

void LCD_FillCircle(uint16_t x, uint16_t y, uint16_t r)
{
	int px;
	int py;
	for (py = -((int)r); py <= (int)r; py++)
	{
		for (px = -((int)r); px <= (int)r; px++)
		{
			if ((px * px + py * py) <= (int)(r * r))
			{
				LCD_DrawPoint((uint16_t)(x + px), (uint16_t)(y + py), LCD.Color);
			}
		}
	}
}

void LCD_DrawImage(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint8_t *pImage)
{
	uint32_t total = (uint32_t)width * height;
	uint32_t i;
	if (pImage == NULL)
	{
		return;
	}
	LCD_SetAddressBegin(x, y, x + width - 1, y + height - 1);
	{
		LCD_Buff[0] = ((uint16_t)pImage[i * 2] << 8) | pImage[i * 2 + 1];
		LCD_WriteBuff(LCD_Buff, 1);
	}
}

void LCD_CopyBuffer(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t *DataBuff)
{
	LCD_DBG("[LCD] LCD_CopyBuffer enter %u,%u %u x %u\r\n", x, y, width, height);
	LCD_SetAddressBegin(x, y, x + width - 1, y + height - 1);
	LCD_WriteBuff(DataBuff, width * height);
	LCD_DBG("[LCD] LCD_CopyBuffer exit\r\n");
}

HAL_StatusTypeDef LCD_SPI_Transmit(SPI_HandleTypeDef *hspi, uint16_t pData, uint32_t Size)
{
	uint32_t index;
	uint8_t buffer[2];

	buffer[0] = (uint8_t)(pData >> 8);
	buffer[1] = (uint8_t)pData;

	LCD_CS_LOW;
	LCD_DC_Data;
	for (index = 0; index < Size; index++)
	{
		if (HAL_SPI_Transmit(hspi, buffer, 2, 1000) != HAL_OK)
		{
			LCD_CS_HIGH;
			return HAL_ERROR;
		}
	}
	LCD_CS_HIGH;
	return HAL_OK;
}

HAL_StatusTypeDef LCD_SPI_TransmitBuffer(SPI_HandleTypeDef *hspi, uint16_t *pData, uint32_t Size)
{
	LCD_CS_LOW;
	LCD_DC_Data;
	if (HAL_SPI_Transmit(hspi, (uint8_t *)pData, Size, 1000) != HAL_OK)
	{
		LCD_CS_HIGH;
		return HAL_ERROR;
	}
	LCD_CS_HIGH;
	return HAL_OK;
}
