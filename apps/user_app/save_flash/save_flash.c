
#include "system/includes.h"
#include "syscfg_id.h"
#include "save_flash.h"
#define CFG_USER_LED_LEDGTH_DATA 3

/* syscfg 单个 id 最多 255 字节，超限时写入会失败 */
typedef char
    save_flash_size_must_fit_syscfg[(sizeof(save_flash_t) <= 255) ? 1 : -1];

/*******************************************************************************************************
**函数名：上电读取FLASH里保存的指令数据
**输  出：
**输  入：读取CFG_USER_COMMAND_BUF_DATA里保存的最后一条接收到的指令，
**描  述：读取CFG_USER_LED_LEDGTH_DATA里保存的第一次上电标志，灯带长度，顺序是：：第1字节：第一次上电标志位，第2、3字节：灯带长度
**说  明：
**版  本：
**修改日期：
*******************************************************************************************************/
void read_flash_device_status_init(void)
{

#if 1
    int res;
    save_flash_t save_flash3;

    memset((u8 *)&save_flash3, 0, sizeof(save_flash_t));

    res = syscfg_read(CFG_USER_LED_LEDGTH_DATA, (u8 *)(&save_flash3),
                      sizeof(save_flash_t));

    os_time_dly(1);

    if (res != (int)sizeof(save_flash_t) ||
        save_flash3.header != SAVE_FLASH_HEADER) //首次上电/读取失败/旧布局
    {

        fc_data_init();
    } else {
        memcpy((u8 *)(&fc_effect), (u8 *)(&save_flash3.fc_save),
               sizeof(fc_effect_t));
    }

    // printf("first read fc_effect.base_ins.mode %u\n", (u16)fc_effect.base_ins.mode);

#endif
}

// 把用户数据写到区域3
void save_user_data_area3(void)
{
    save_flash_t save_data;
    save_data.header = SAVE_FLASH_HEADER;

    memcpy((u8 *)(&save_data.fc_save), (u8 *)(&fc_effect), sizeof(fc_effect_t));
    syscfg_write(CFG_USER_LED_LEDGTH_DATA, (u8 *)(&save_data),
                 sizeof(save_flash_t));
}
