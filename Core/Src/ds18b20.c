#include "ds18b20.h"
#include "main.h"
#include "delay.h"

/* 使用统一的宏定义 */
#define DS18B20_DQ_OUT_LOW      DS18B20_DATA_OUT(LOW)
#define DS18B20_DQ_OUT_HIGH     DS18B20_DATA_OUT(HIGH)
#define DS18B20_DQ_IN           DS18B20_DATA_IN()

void DS18B20_Rst(void)
{
	DS18B20_DQ_OUT_LOW;         //拉低总线并延时 750us
	delay_us(750);

	DS18B20_DQ_OUT_HIGH;        //释放总线为高电平并延时等待 15~60us
	delay_us(15);
}

uint8_t DS18B20_Check(void)
{
	uint8_t retry = 0;                      //脉冲持续时间

	while(DS18B20_DQ_IN && retry < 200){    //等待 DQ 变低，等待 200us
		retry++;
		delay_us(1);
	}

	if(retry >= 200)
		return 1;
	else
		retry = 0;


	while(!DS18B20_DQ_IN && retry < 240){    //判断 DS18B20 是否释放总线
		retry++;
		delay_us(1);
	}

	if(retry >= 240)
		return 2;

	return 0;
}

uint8_t DS18B20_Init(void)
{
	GPIO_InitTypeDef gpio_init_struct;

	DS18B20_DQ_GPIO_CLK_ENABLE();   /* 开启 DQ 引脚时钟 */

	gpio_init_struct.Pin = DS18B20_DQ_GPIO_PIN;
	gpio_init_struct.Mode = GPIO_MODE_OUTPUT_OD;            /* 开漏输出 */
	gpio_init_struct.Pull = GPIO_PULLUP;                    /* 上拉 */
	gpio_init_struct.Speed = GPIO_SPEED_FREQ_HIGH;          /* 高速 */
	HAL_GPIO_Init(DS18B20_DQ_GPIO_PORT, &gpio_init_struct); /* 初始化 DS18B20_DQ 引脚 */

	DS18B20_Rst();
	return DS18B20_Check();
}

void DS18B20_Write_Byte(uint8_t data)
{
	uint8_t i;
	uint8_t databit;

	for(i = 0; i < 8; i++){
		databit = data & 0x01;       //取数据最低位
		data = data >> 1;            //右移一位
		if(databit){                 //当前位写 1
			DS18B20_DQ_OUT_LOW;
			delay_us(2);
			DS18B20_DQ_OUT_HIGH;
			delay_us(60);
		}else{                       //当前位写 0
			DS18B20_DQ_OUT_LOW;
			delay_us(60);
			DS18B20_DQ_OUT_HIGH;
			delay_us(2);
		}
	}
}

uint8_t DS18B20_Read_Bit(void){
	uint8_t data;

	DS18B20_DQ_OUT_LOW;     //至少拉低 1us，开始读时序
	delay_us(2);
	DS18B20_DQ_OUT_HIGH;
	delay_us(12);

	if(DS18B20_DQ_IN)
		data = 1;           //读到 1
	else
		data = 0;           //读到 0

	delay_us(50);
	return data;
}

uint8_t DS18B20_Read_Byte(void){
	uint8_t i, b, data;
	data = 0;
	for(i = 0; i < 8; i++){
		b = DS18B20_Read_Bit();
		data |= b << i;         /* 填充 data 的每一位 */
	}
	return data;
}

float DS18B20_Get_Temp(void){
	uint8_t TL, TH;
	int16_t temp_raw;
	float temperature;

	/* 第一次复位和启动转换 */
	DS18B20_Rst();
	if(DS18B20_Check() != 0)
		return -999.0f;  // 复位失败，返回明显错误值

	DS18B20_Write_Byte(0xCC);       /* 跳过 ROM */
	DS18B20_Write_Byte(0x44);       /* 温度转换 */

	/* 等待转换完成（根据数据手册，最长 750ms） */
	HAL_Delay(750);

	/* 第二次复位并读取温度 */
	DS18B20_Rst();
	if(DS18B20_Check() != 0)
		return -999.0f;  // 复位失败

	DS18B20_Write_Byte(0xCC);
	DS18B20_Write_Byte(0xBE);       /* 读暂存器 */

	TL = DS18B20_Read_Byte();
	TH = DS18B20_Read_Byte();

	/* 调试用：可以检查原始数据 */
	// 如果 TL=0xFF 且 TH=0xFF，说明通信失败
	if(TL == 0xFF && TH == 0xFF)
	{
		return -998.0f;  // 通信失败标志
	}

	temp_raw = (int16_t)((TH << 8) | TL);

	/* DS18B20 分辨率是 12 位，最低 4 位是小数部分 */
	/* 实际温度 = temp_raw × 0.0625 */
	temperature = (float)temp_raw * 0.0625f;

	/* 有效性检查：DS18B20 测量范围是 -55°C ~ +125°C */
	if(temperature < -60.0f || temperature > 130.0f)
	{
		return -997.0f;  // 超出合理范围
	}

	return temperature;
}

int32_t DS18B20_Get_Temp_x100(void)
{
	uint8_t TL, TH;
	int16_t temp_raw;
	int32_t temp_x100;  // 温度×100，保留 2 位小数

	/* 第一次复位和启动转换 */
	DS18B20_Rst();
	if(DS18B20_Check() != 0)
		return -99900;  // 复位失败标志

	DS18B20_Write_Byte(0xCC);       /* 跳过 ROM */
	DS18B20_Write_Byte(0x44);       /* 温度转换 */

	/* 等待转换完成 */
	HAL_Delay(750);

	/* 第二次复位并读取温度 */
	DS18B20_Rst();
	if(DS18B20_Check() != 0)
		return -99900;  // 复位失败

	DS18B20_Write_Byte(0xCC);
	DS18B20_Write_Byte(0xBE);       /* 读暂存器 */

	TL = DS18B20_Read_Byte();
	TH = DS18B20_Read_Byte();

	/* 检查通信是否成功 */
	if(TL == 0xFF && TH == 0xFF)
	{
		return -99800;  // 通信失败
	}

	temp_raw = (int16_t)((TH << 8) | TL);

	/* 将温度转换为×100 的形式 */
	/* 原始公式：temperature = temp_raw × 0.0625 */
	/* 转换为：temp_x100 = temp_raw × 0.0625 × 100 = temp_raw × 6.25 */
	/* 为了避免浮点：temp_x100 = (temp_raw × 25) / 4 */
	temp_x100 = (int32_t)(((int32_t)temp_raw * 25) / 4);

	/* 有效性检查：-6000 ~ +13000 (-60.00°C ~ +130.00°C) */
	if(temp_x100 < -6000 || temp_x100 > 13000)
	{
		return -99700;  // 超出合理范围
	}

	return temp_x100;
}

uint8_t DS18B20_Test_Pin(void){
	uint8_t status;

	status = DS18B20_Init();

	if(status == 0){
		HAL_Delay(750);
		return 0;
	}

	return status;
}
