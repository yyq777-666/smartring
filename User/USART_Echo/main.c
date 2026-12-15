#include "stm32f10x.h"
#include "usart.h"

/**
  * @brief  串口回响实验主函数
  *         电脑用串口助手发送任意字符，单片机收到后原样回传
  */
int main(void)
{
	/* 串口1初始化：波特率 115200，8位数据，1位停止，无校验 */
	USART1_Init(115200);

	/* 上电提示，串口助手中可见 */
	printf("\r\nUSART1 Echo Ready, 115200 8-N-1\r\n");
	printf("Type anything, the board will send it back.\r\n");

	while (1)
	{
		/* 回响在 USART1 中断服务函数中完成，主循环空闲 */
	}
}

/*********************************************END OF FILE**********************/
