#include "rtc.h"

/* 备份寄存器里用来标记“RTC 已经配置过”的魔数 */
#define RTC_MAGIC			0xA5A5
#define RTC_BKP_DR			BKP_DR1

/* 2000-01-01 00:00:00 对应的 Unix 时间戳 */
#define SEC_2000			946684800UL
#define SECS_PER_DAY		86400UL

static uint8_t s_lse_ok = 0;

/* ============ 公历 <-> 天数（Howard Hinnant 算法） ============ */
static int32_t DaysFromCivil(int32_t y, uint32_t m, uint32_t d)
{
	int32_t  era, mp, yy, doy, doe;
	uint32_t yoe;

	yy  = y - ((m <= 2) ? 1 : 0);
	era = (yy >= 0 ? yy : yy - 399) / 400;
	yoe = (uint32_t)(yy - era * 400);
	mp  = (int32_t)m + ((m > 2) ? -3 : 9);
	doy = (153 * mp + 2) / 5 + (int32_t)d - 1;
	doe = (int32_t)yoe * 365 + (int32_t)yoe / 4 - (int32_t)yoe / 100 + doy;

	return era * 146097 + doe - 719468;
}

static void CivilFromDays(int32_t z, int32_t *y, uint32_t *m, uint32_t *d)
{
	int32_t  era, yoe, yy, doy, mp, doe_i;

	z  += 719468;
	era = (z >= 0 ? z : z - 146096) / 146097;
	doe_i = z - era * 146097;
	yoe = (doe_i - doe_i / 1460 + doe_i / 36524 - doe_i / 146096) / 365;
	yy  = yoe + era * 400;
	doy = doe_i - (365 * yoe + yoe / 4 - yoe / 100);
	mp  = (5 * doy + 2) / 153;

	*d = (uint32_t)(doy - (153 * mp + 2) / 5 + 1);
	*m = (uint32_t)(mp < 10 ? (mp + 3) : (mp - 9));
	*y = yy + ((mp < 10) ? 1 : 0);
}

/* 日期时间 -> 相对 2000-01-01 00:00:00 的秒数 */
static uint32_t MakeSeconds(uint16_t year, uint8_t month, uint8_t day,
                            uint8_t hour, uint8_t minute, uint8_t second)
{
	uint32_t unix_sec;

	unix_sec = (uint32_t)DaysFromCivil((int32_t)year, month, day) * SECS_PER_DAY
	           + (uint32_t)hour * 3600UL
	           + (uint32_t)minute * 60UL
	           + (uint32_t)second;

	return unix_sec - SEC_2000;
}

/**
  * @brief  配置 RTC 时钟源：优先 LSE（32.768kHz 晶振），失败退回 LSI
  */
static void RTC_ConfigClockSource(void)
{
	uint32_t timeout = 0x000FFFFF;

	BKP_DeInit();

	/* ---- 先试 LSE ---- */
	RCC_LSEConfig(RCC_LSE_ON);
	while ((RCC_GetFlagStatus(RCC_FLAG_LSERDY) == RESET) && (--timeout != 0))
	{
	}

	if (RCC_GetFlagStatus(RCC_FLAG_LSERDY) != RESET)
	{
		s_lse_ok = 1;
		RCC_RTCCLKConfig(RCC_RTCCLKSource_LSE);
		RCC_RTCCLKCmd(ENABLE);
		RTC_WaitForSynchro();
		RTC_WaitForLastTask();
		RTC_SetPrescaler(32767);			/* 32768 / (32767+1) = 1Hz */
		RTC_WaitForLastTask();
	}
	else
	{
		/* ---- LSE 起不来，用内部 LSI（约 40kHz，会走不准） ---- */
		RCC_LSEConfig(RCC_LSE_OFF);
		RCC_LSICmd(ENABLE);
		timeout = 0x000FFFFF;
		while ((RCC_GetFlagStatus(RCC_FLAG_LSIRDY) == RESET) && (--timeout != 0))
		{
		}

		s_lse_ok = 0;
		RCC_RTCCLKConfig(RCC_RTCCLKSource_LSI);
		RCC_RTCCLKCmd(ENABLE);
		RTC_WaitForSynchro();
		RTC_WaitForLastTask();
		RTC_SetPrescaler(39999);			/* 40000 / (39999+1) = 1Hz */
		RTC_WaitForLastTask();
	}
}

void RTC_Init(void)
{
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_PWR | RCC_APB1Periph_BKP, ENABLE);
	PWR_BackupAccessCmd(ENABLE);

	if (BKP_ReadBackupRegister(RTC_BKP_DR) != RTC_MAGIC)
	{
		/* 第一次上电：配置时钟源 + 写入默认时间 2026-12-21 09:00:00 */
		RTC_ConfigClockSource();
		RTC_SetSeconds(MakeSeconds(2026, 12, 21, 9, 0, 0));
		BKP_WriteBackupRegister(RTC_BKP_DR, RTC_MAGIC);
	}
	else
	{
		RTC_WaitForSynchro();
		RTC_WaitForLastTask();
	}
}

uint32_t RTC_GetSeconds(void)
{
	return RTC_GetCounter();
}

void RTC_SetSeconds(uint32_t sec)
{
	RTC_WaitForLastTask();
	RTC_SetCounter(sec);
	RTC_WaitForLastTask();
}

void RTC_GetDateTime(uint16_t *year, uint8_t *month, uint8_t *day,
                     uint8_t *hour, uint8_t *minute, uint8_t *second)
{
	uint32_t sec  = RTC_GetCounter();
	uint32_t days = sec / SECS_PER_DAY;
	uint32_t rem  = sec % SECS_PER_DAY;
	int32_t  y;
	uint32_t m, d;

	CivilFromDays((int32_t)days + (int32_t)(SEC_2000 / SECS_PER_DAY), &y, &m, &d);

	if (year   != 0) { *year   = (uint16_t)y; }
	if (month  != 0) { *month  = (uint8_t)m; }
	if (day    != 0) { *day    = (uint8_t)d; }
	if (hour   != 0) { *hour   = (uint8_t)(rem / 3600UL); }
	if (minute != 0) { *minute = (uint8_t)((rem % 3600UL) / 60UL); }
	if (second != 0) { *second = (uint8_t)(rem % 60UL); }
}

uint8_t RTC_SetDateTime(uint16_t year, uint8_t month, uint8_t day,
                        uint8_t hour, uint8_t minute, uint8_t second)
{
	if ((year < 2000) || (year > 2099) ||
	    (month < 1) || (month > 12) ||
	    (day < 1) || (day > 31) ||
	    (hour > 23) || (minute > 59) || (second > 59))
	{
		return 0;
	}

	RTC_SetSeconds(MakeSeconds(year, month, day, hour, minute, second));

	return 1;
}

uint8_t RTC_IsLSE(void)
{
	return s_lse_ok;
}

/*********************************************END OF FILE**********************/
