#include "oled.h"
#include "stdlib.h"
#include "oledfont.h"  	 
 
 
u8 OLED_GRAM[144][8];

/* 运行时 I2C 写地址（探针或宏）；自检在无 ACK 时会在 0x78/0x7A 间盲试 */
static u8 g_oled_i2c_addr8 = 0x78u;

volatile u8 g_oled_i2c_ack_ok = 0;

/* 须在本文件内先于 oled_i2c_probe_address 定义，避免 C99 隐式声明 */
static void oled_i2c_delay(void)
{
	delay_us(28);
}

/* 从机卡死时 SDA 可能被拉低：在发 Start 前给 SCL 若干脉冲释放总线 */
static void oled_i2c_bus_recovery(void)
{
	u8 i;

	OLED_SCLK_Set();
	OLED_SDIN_Set();
	oled_i2c_delay();
	for (i = 0; i < 9u; i++) {
		OLED_SCLK_Clr();
		oled_i2c_delay();
		OLED_SCLK_Set();
		oled_i2c_delay();
	}
	OLED_SCLK_Clr();
	OLED_SDIN_Set();
	oled_i2c_delay();
}

/* 发送 7 位地址+W 后读 ACK：从机应答则 SDA 为低。返回 1=有应答，0=无 */
static u8 oled_i2c_probe_address(u8 addr8_w)
{
	u8 i, dat, ack;

	dat = addr8_w;
	I2C_Start();
	for (i = 0; i < 8; i++) {
		OLED_SCLK_Clr();
		oled_i2c_delay();
		if (dat & 0x80)
			OLED_SDIN_Set();
		else
			OLED_SDIN_Clr();
		oled_i2c_delay();
		OLED_SCLK_Set();
		oled_i2c_delay();
		OLED_SCLK_Clr();
		oled_i2c_delay();
		dat <<= 1;
	}
	OLED_SDIN_Set();
	oled_i2c_delay();
	OLED_SCLK_Set();
	oled_i2c_delay();
	ack = (GPIO_ReadInputDataBit(GPIOB, OLED_PIN_SDA) == Bit_RESET) ? 1u : 0u;
	OLED_SCLK_Clr();
	oled_i2c_delay();
	I2C_Stop();
	return ack;
}

static void oled_probe_select_addr(void)
{
	g_oled_i2c_ack_ok = 0;
	if (oled_i2c_probe_address(0x78u)) {
		g_oled_i2c_addr8 = 0x78u;
		g_oled_i2c_ack_ok = 1u;
	} else if (oled_i2c_probe_address(0x7Au)) {
		g_oled_i2c_addr8 = 0x7Au;
		g_oled_i2c_ack_ok = 1u;
	} else {
		g_oled_i2c_addr8 = (u8)OLED_I2C_ADDR8_W;
		g_oled_i2c_ack_ok = 0u;
	}
}

//反显函数
void OLED_ColorTurn(u8 i)
{
	if(i==0)
		{
			OLED_WR_Byte(0xA6,OLED_CMD);//正常显示
		}
	if(i==1)
		{
			OLED_WR_Byte(0xA7,OLED_CMD);//反色显示
		}
}
 
//屏幕旋转180度
void OLED_DisplayTurn(u8 i)
{
	if(i==0)
		{
			OLED_WR_Byte(0xC8,OLED_CMD);//正常显示
			OLED_WR_Byte(0xA1,OLED_CMD);
		}
	if(i==1)
		{
			OLED_WR_Byte(0xC0,OLED_CMD);//反转显示
			OLED_WR_Byte(0xA0,OLED_CMD);
		}
}
 
//起始信号
void I2C_Start(void)
{
	OLED_SDIN_Set(); oled_i2c_delay();
	OLED_SCLK_Set(); oled_i2c_delay();
	OLED_SDIN_Clr(); oled_i2c_delay();
	OLED_SCLK_Clr(); oled_i2c_delay();
}

//结束信号
void I2C_Stop(void)
{
	OLED_SCLK_Set(); oled_i2c_delay();
	OLED_SDIN_Clr(); oled_i2c_delay();
	OLED_SDIN_Set(); oled_i2c_delay();
}

//等待信号响应
void I2C_WaitAck(void) //测数据信号的电平
{
	OLED_SCLK_Set(); oled_i2c_delay();
	OLED_SCLK_Clr(); oled_i2c_delay();
}
 
//写入一个字节
void Send_Byte(u8 dat)
{
	u8 i;
	for (i = 0; i < 8; i++) {
		OLED_SCLK_Clr();
		oled_i2c_delay();
		if (dat & 0x80)
			OLED_SDIN_Set();
		else
			OLED_SDIN_Clr();
		oled_i2c_delay();
		OLED_SCLK_Set();
		oled_i2c_delay();
		OLED_SCLK_Clr();
		oled_i2c_delay();
		dat <<= 1;
	}
}
 
//发送一个字节
//向SSD1306写入一个字节。
//mode:数据/命令标志 0,表示命令;1,表示数据;
void OLED_WR_Byte(u8 dat,u8 mode)
{
	I2C_Start();
	Send_Byte(g_oled_i2c_addr8);
	I2C_WaitAck();
	if(mode){Send_Byte(0x40);}
	else{Send_Byte(0x00);}
	I2C_WaitAck();
	Send_Byte(dat);
	I2C_WaitAck();
	I2C_Stop();
}
 
//开启OLED显示 
void OLED_DisPlay_On(void)
{
	OLED_WR_Byte(0x8D,OLED_CMD);//电荷泵使能
	OLED_WR_Byte(0x14,OLED_CMD);//开启电荷泵
	OLED_WR_Byte(0xAF,OLED_CMD);//点亮屏幕
}
 
//关闭OLED显示 
void OLED_DisPlay_Off(void)
{
	OLED_WR_Byte(0x8D,OLED_CMD);//电荷泵使能
	OLED_WR_Byte(0x10,OLED_CMD);//关闭电荷泵
	OLED_WR_Byte(0xAF,OLED_CMD);//关闭屏幕
}
 
//更新显存到OLED	
void OLED_Refresh(void)
{
	u8 i,n;
	for(i=0;i<8;i++)
	{
	   OLED_WR_Byte(0xb0+i,OLED_CMD); //设置行起始地址
	   OLED_WR_Byte(0x00,OLED_CMD);   //设置低列起始地址
	   OLED_WR_Byte(0x10,OLED_CMD);   //设置高列起始地址
	   for(n=0;n<128;n++)
		 OLED_WR_Byte(OLED_GRAM[n][i],OLED_DATA);
  }
}

void OLED_RefreshPages(u8 page_start, u8 page_end_inclusive)
{
	u8 i, n;

	if (page_start > 7u)
		page_start = 7u;
	if (page_end_inclusive > 7u)
		page_end_inclusive = 7u;
	if (page_start > page_end_inclusive) {
		u8 t = page_start;
		page_start = page_end_inclusive;
		page_end_inclusive = t;
	}
	for (i = page_start; i <= page_end_inclusive; i++) {
		OLED_WR_Byte((u8)(0xb0 + i), OLED_CMD);
		OLED_WR_Byte(0x00, OLED_CMD);
		OLED_WR_Byte(0x10, OLED_CMD);
		for (n = 0u; n < 128u; n++)
			OLED_WR_Byte(OLED_GRAM[n][i], OLED_DATA);
	}
}

void OLED_ClearGramLine16(u8 y)
{
	u8 n;
	u8 p0 = (u8)(y >> 3);
	u8 p1 = (u8)(p0 + 1u);

	if (p1 > 7u)
		return;
	for (n = 0u; n < 128u; n++) {
		OLED_GRAM[n][p0] = 0;
		OLED_GRAM[n][p1] = 0;
	}
}

void OLED_ClearGramSpan16(u8 x0, u8 width_px, u8 y)
{
	u8 p0 = (u8)(y >> 3);
	u8 p1 = (u8)(p0 + 1u);
	u16 n, xe;

	if (p1 > 7u)
		return;
	if (x0 >= 128u)
		return;
	xe = (u16)x0 + (u16)width_px;
	if (xe > 128u)
		xe = 128u;
	for (n = (u16)x0; n < xe; n++) {
		OLED_GRAM[n][p0] = 0;
		OLED_GRAM[n][p1] = 0;
	}
}

void OLED_ClearGramBuffer(void)
{
	u8 i, n;

	for (i = 0u; i < 8u; i++) {
		for (n = 0u; n < 128u; n++)
			OLED_GRAM[n][i] = 0;
	}
}

//清屏函数
void OLED_Clear(void)
{
	u8 i,n;
	for(i=0;i<8;i++)
	{
	   for(n=0;n<128;n++)
			{
			 OLED_GRAM[n][i]=0;//清除所有数据
			}
  }
	OLED_Refresh();//更新显示
}
 
//画点 
//x:0~127
//y:0~63
void OLED_DrawPoint(u8 x,u8 y)
{
	u8 i,m,n;
	i=y/8;
	m=y%8;
	n=1<<m;
	OLED_GRAM[x][i]|=n;
}
 
//清除一个点
//x:0~127
//y:0~63
void OLED_ClearPoint(u8 x,u8 y)
{
	u8 i,m,n;
	i=y/8;
	m=y%8;
	n=1<<m;
	OLED_GRAM[x][i] &= (u8)~n;
}
 
 
//画线
//x:0~128
//y:0~64
void OLED_DrawLine(u8 x1,u8 y1,u8 x2,u8 y2)
{
	u8 i,k,k1,k2,y0;
	if((x1<0)||(x2>128)||(y1<0)||(y2>64)||(x1>x2)||(y1>y2))return;
	if(x1==x2)    //画竖线
	{
			for(i=0;i<(y2-y1);i++)
			{
				OLED_DrawPoint(x1,y1+i);
			}
  }
	else if(y1==y2)   //画横线
	{
			for(i=0;i<(x2-x1);i++)
			{
				OLED_DrawPoint(x1+i,y1);
			}
  }
	else      //画斜线
	{
		k1=y2-y1;
		k2=x2-x1;
		k=k1*10/k2;
		for(i=0;i<(x2-x1);i++)
			{
			  OLED_DrawPoint(x1+i,y1+i*k/10);
			}
	}
}
//x,y:圆心坐标
//r:圆的半径
void OLED_DrawCircle(u8 x,u8 y,u8 r)
{
	int a, b,num;
    a = 0;
    b = r;
    while(2 * b * b >= r * r)      
    {
        OLED_DrawPoint(x + a, y - b);
        OLED_DrawPoint(x - a, y - b);
        OLED_DrawPoint(x - a, y + b);
        OLED_DrawPoint(x + a, y + b);
 
        OLED_DrawPoint(x + b, y + a);
        OLED_DrawPoint(x + b, y - a);
        OLED_DrawPoint(x - b, y - a);
        OLED_DrawPoint(x - b, y + a);
        
        a++;
        num = (a * a + b * b) - r*r;//计算画的点离圆心的距离
        if(num > 0)
        {
            b--;
            a--;
        }
    }
}
 
 
 
//在指定位置显示一个字符,包括部分字符
//x:0~127
//y:0~63
//size:选择字体 12/16/24
//取模方式 逐列式
void OLED_ShowChar(u8 x,u8 y,u8 chr,u8 size1)
{
	u8 i,m,temp,size2,chr1;
	u8 y0=y;
	size2=(size1/8+((size1%8)?1:0))*(size1/2);  //得到字体一个字符对应点阵集所占的字节数
	chr1 = (u8)(chr - (u8)' ');
	if (chr1 > 94u)
		chr1 = 0u; /* guard: bad encoding / garbage -> space */
	for(i=0;i<size2;i++)
	{
		if(size1==12)
        {temp=asc2_1206[chr1][i];} //调用1206字体
		else if(size1==16)
        {temp=asc2_1608[chr1][i];} //调用1608字体
		else if(size1==24)
        {temp=asc2_2412[chr1][i];} //调用2412字体
		else return;
				for(m=0;m<8;m++)           //写入数据
				{
					if(temp&0x80)OLED_DrawPoint(x,y);
					else OLED_ClearPoint(x,y);
					temp<<=1;
					y++;
					if((y-y0)==size1)
					{
						y=y0;
						x++;
						break;
          }
				}
  }
}
 
 
//显示字符串
//x,y:起点坐标  
//size1:字体大小 
//*chr:字符串起始地址 
void OLED_ShowString(u8 x, u8 y, const char *chr, u8 size1)
{
	while ((*chr >= ' ') && (*chr <= '~'))
	{
		OLED_ShowChar(x,y,*chr,size1);
		x+=size1/2;
		if(x>128-size1)  //换行
		{
			x=0;
			y+=2;
    }
		chr++;
  }
}
 
//m^n
u32 OLED_Pow(u8 m,u8 n)
{
	u32 result=1;
	while(n--)
	{
	  result*=m;
	}
	return result;
}
 
////显示2个数字
////x,y :起点坐标	 
////len :数字的位数
////size:字体大小
void OLED_ShowNum(u8 x,u8 y,u32 num,u8 len,u8 size1)
{
	u8 t,temp;
	for(t=0;t<len;t++)
	{
		temp=(num/OLED_Pow(10,len-t-1))%10;
			if(temp==0)
			{
				OLED_ShowChar(x+(size1/2)*t,y,'0',size1);
      }
			else 
			{
			  OLED_ShowChar(x+(size1/2)*t,y,temp+'0',size1);
			}
  }
}
 
//显示汉字
//x,y:起点坐标
//num:汉字对应的序号
//取模方式 列行式
void OLED_ShowChinese(u8 x,u8 y,u8 num,u8 size1)
{
	u8 i,m,n=0,temp,chr1;
	u8 x0=x,y0=y;
	u8 size3=size1/8;
	while(size3--)
	{
		chr1=num*size1/8+n;
		n++;
			for(i=0;i<size1;i++)
			{
				if(size1==16)
						{temp=Hzk1[chr1][i];}//调用16*16字体
				else if(size1==24)
						{temp=Hzk2[chr1][i];}//调用24*24字体
				else if(size1==32)       
						{temp=Hzk3[chr1][i];}//调用32*32字体
				else if(size1==64)
						{temp=Hzk4[chr1][i];}//调用64*64字体
				else return;
							
						for (m = 0; m < 8; m++) {
							if (temp & 0x80)
								OLED_DrawPoint(x, y);
							else
								OLED_ClearPoint(x, y);
							temp <<= 1;
							y++;
						}
							x++;
							if((x-x0)==size1)
							{x=x0;y0=y0+8;}
							y=y0;
			 }
	}
}
 
//显示汉字
//x,y:起点坐标
//num:汉字对应的序号
//取模方式 列行式
void OLED_ShowChinese2(u8 x,u8 y,u8 num,u8 size1)
{
	u8 i,m,n=0,temp,chr1;
	u8 x0=x,y0=y;
	u8 size3=size1/8;
	while(size3--)
	{
		chr1=num*size1/8+n;
		n++;
			for(i=0;i<size1;i++)
			{
				if(size1==16)
						{temp=Hzk5[chr1][i];}//调用16*16字体
				else if(size1==24)
						{temp=Hzk2[chr1][i];}//调用24*24字体
				else if(size1==32)       
						{temp=Hzk3[chr1][i];}//调用32*32字体
				else if(size1==64)
						{temp=Hzk4[chr1][i];}//调用64*64字体
				else return;
							
						for (m = 0; m < 8; m++) {
							if (temp & 0x80)
								OLED_DrawPoint(x, y);
							else
								OLED_ClearPoint(x, y);
							temp <<= 1;
							y++;
						}
							x++;
							if((x-x0)==size1)
							{x=x0;y0=y0+8;}
							y=y0;
			 }
	}
}
 
//显示汉字
//x,y:起点坐标
//num:汉字对应的序号
//取模方式 列行式
void OLED_ShowChinese3(u8 x,u8 y,u8 num,u8 size1)
{
	u8 i,m,n=0,temp,chr1;
	u8 x0=x,y0=y;
	u8 size3=size1/8;
	while(size3--)
	{
		chr1=num*size1/8+n;
		n++;
			for(i=0;i<size1;i++)
			{
				if(size1==16)
						{temp=Hzk6[chr1][i];}//调用16*16字体
				else return;
							
						for (m = 0; m < 8; m++) {
							if (temp & 0x80)
								OLED_DrawPoint(x, y);
							else
								OLED_ClearPoint(x, y);
							temp <<= 1;
							y++;
						}
							x++;
							if((x-x0)==size1)
							{x=x0;y0=y0+8;}
							y=y0;
			 }
	}
}
 
//num 显示汉字的个数
//space 上一遍的尾和下一遍的头的间隔
void OLED_ScrollDisplay(u8 num,u8 space)
{
	u8 i,n,t=0,m=0,r;
	int c=161;
	while(c)
	{
		if(m==0)
		{
			OLED_ShowChinese(128,0,t,16); //写入一个汉字保存在OLED_GRAM[][]数组中
			OLED_ShowChinese(128,16,t,16); //写入一个汉字保存在OLED_GRAM[][]数组中
			OLED_ShowChinese(128,32,t,16); //写入一个汉字保存在OLED_GRAM[][]数组中
			OLED_ShowChinese(128,48,t,16); //写入一个汉字保存在OLED_GRAM[][]数组中
			t++;
		}
		if(t==num)
			{
				for(r=0;r<16*space;r++)      //显示间隔
				 {
					for(i=0;i<144;i++)
						{
							for(n=0;n<8;n++)
							{
								OLED_GRAM[i-1][n]=OLED_GRAM[i][n];
							}
						}
           OLED_Refresh();
				 }
        t=0;
      }
		m++;
		if(m==16){m=0;}
		for(i=0;i<144;i++)   //实现左移
		{
			for(n=0;n<8;n++)
			{
				OLED_GRAM[i-1][n]=OLED_GRAM[i][n];
			}
		}
		OLED_Refresh();
		c--;
		if (c==0) break;
	}
}
 
//配置写入数据的起始位置
void OLED_WR_BP(u8 x,u8 y)
{
	OLED_WR_Byte(0xb0+y,OLED_CMD);//设置行起始地址
	OLED_WR_Byte(((x&0xf0)>>4)|0x10,OLED_CMD);
	OLED_WR_Byte((x&0x0f),OLED_CMD);
}
 
//x0,y0：起点坐标
//x1,y1：终点坐标
//BMP[]：要写入的图片数组
void OLED_ShowPicture(u8 x0,u8 y0,u8 x1,u8 y1,u8 BMP[])
{
	u32 j=0;
	u8 x=0,y=0;
	if(y%8==0)y=0;
	else y+=1;
	for(y=y0;y<y1;y++)
	 {
		 OLED_WR_BP(x0,y);
		 for(x=x0;x<x1;x++)
		 {
			 OLED_WR_Byte(BMP[j],OLED_DATA);
			 j++;
     }
	 }
}

/* SSD1306 寄存器序列 + 开显示（不清 GRAM，便于自检重复调用） */
static void oled_panel_registers_init(void)
{
	OLED_WR_Byte(0xAE, OLED_CMD);
	OLED_WR_Byte(0x00, OLED_CMD);
	OLED_WR_Byte(0x10, OLED_CMD);
	OLED_WR_Byte(0x40, OLED_CMD);
	OLED_WR_Byte(0x81, OLED_CMD);
	OLED_WR_Byte(0xCF, OLED_CMD); /* contrast; must be command stream, not 0x40 data */
#if OLED_SEGCOM_ALT
	OLED_WR_Byte(0xA0, OLED_CMD); /* segment remap */
	OLED_WR_Byte(0xC0, OLED_CMD); /* COM scan */
#else
	OLED_WR_Byte(0xA1, OLED_CMD);
	OLED_WR_Byte(0xC8, OLED_CMD);
#endif
	OLED_WR_Byte(0xA6, OLED_CMD);
	OLED_WR_Byte(0xA8, OLED_CMD);
	OLED_WR_Byte(0x3f, OLED_CMD);
	OLED_WR_Byte(0xD3, OLED_CMD);
	OLED_WR_Byte(0x00, OLED_CMD);
	OLED_WR_Byte(0xd5, OLED_CMD);
	OLED_WR_Byte(0x80, OLED_CMD);
	OLED_WR_Byte(0xD9, OLED_CMD);
	OLED_WR_Byte(0xF1, OLED_CMD);
	OLED_WR_Byte(0xDA, OLED_CMD);
	OLED_WR_Byte(0x12, OLED_CMD);
	OLED_WR_Byte(0xDB, OLED_CMD);
	OLED_WR_Byte(0x40, OLED_CMD);
	OLED_WR_Byte(0x20, OLED_CMD);
	OLED_WR_Byte(0x02, OLED_CMD);
	OLED_WR_Byte(0x8D, OLED_CMD);
	OLED_WR_Byte(0x14, OLED_CMD);
	OLED_WR_Byte(0xA4, OLED_CMD);
	OLED_WR_Byte(0xA6, OLED_CMD);
	OLED_WR_Byte(0xAF, OLED_CMD);
	OLED_DisPlay_On();
}

void OLED_ScreenFill(u8 pattern)
{
	u8 i, n;

	for (i = 0; i < 8; i++) {
		for (n = 0; n < 128; n++)
			OLED_GRAM[n][i] = pattern;
	}
	OLED_Refresh();
}

void OLED_SetContrast(u8 level)
{
	OLED_WR_Byte(0x81, OLED_CMD);
	OLED_WR_Byte(level, OLED_CMD); /* contrast byte is command stream, not GDDRAM */
}

/*
 * 上电自检：若 I2C 已探到 ACK，只用当前 g_oled_i2c_addr8 做一遍亮屏+文字；
 * 否则盲试 0x78/0x7A 两轮（无总线反馈时的退而求其次）。
 */
void OLED_SelfTest_Visual(void)
{
	u8 prefer = (u8)OLED_I2C_ADDR8_W;
	u8 alt = (prefer == 0x78u) ? 0x7Au : 0x78u;
	u8 pass;

	if (g_oled_i2c_ack_ok) {
		oled_panel_registers_init();
		OLED_SetContrast(0xFF);
		OLED_ScreenFill(0xFF);
		delay_ms(350);
		OLED_SetContrast(0xCF);
		OLED_ScreenFill(0x00);
		delay_ms(100);
		OLED_ShowString(0, 16, "OLED OK", 16);
		OLED_Refresh();
		delay_ms(900);
		OLED_Clear();
		return;
	}

	for (pass = 0; pass < 2; pass++) {
		g_oled_i2c_addr8 = (pass == 0) ? prefer : alt;
		oled_panel_registers_init();
		OLED_SetContrast(0xFF);
		OLED_ScreenFill(0xFF);
		delay_ms(350);
	}
	g_oled_i2c_addr8 = prefer;
	oled_panel_registers_init();
	OLED_SetContrast(0xCF);
	OLED_ScreenFill(0x00);
	delay_ms(100);
	OLED_ShowString(0, 16, "OLED OK", 16);
	OLED_Refresh();
	delay_ms(900);
	OLED_Clear();
}

//OLED的初始化
void OLED_Init(void)
{
	GPIO_InitTypeDef  GPIO_InitStructure;
 
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);

	GPIO_InitStructure.GPIO_Pin = OLED_PIN_SCL | OLED_PIN_SDA;
	/* 开漏 + 模组上拉；2MHz 边沿更缓，长线杜邦线时比 50MHz 不易误码 */
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_OD;
	GPIO_InitStructure.GPIO_Speed = GPIO_Speed_2MHz;
	GPIO_Init(GPIOB, &GPIO_InitStructure);
	OLED_SCLK_Set();
	OLED_SDIN_Set();

	/* 模组上电稳定；Type-C 供电、杜邦线较长时可再略加长 */
	delay_ms(900);
	oled_i2c_bus_recovery();

	oled_probe_select_addr();
	oled_panel_registers_init();
	OLED_Clear();
	delay_ms(50);
	/* 部分模组冷启动一次 init 未锁存，再写一遍寄存器序列 */
	oled_panel_registers_init();
	OLED_Clear();
}