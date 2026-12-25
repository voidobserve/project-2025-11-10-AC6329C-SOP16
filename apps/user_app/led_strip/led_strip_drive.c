#include "led_strip_sys.h"
#include "led_strip_drive.h"
#include "asm/adc_api.h"
#include "asm/mcpwm.h"
#include "led_strand_effect.h"

#define LEDC_PIN IO_PORTB_07
// #define LEDC_PIN    IO_PORTA_01

#define _R_PIN IO_PORTA_01
#define _G_PIN IO_PORTA_02
#define _B_PIN IO_PORTA_07
#define _C_PIN IO_PORTB_06

#define MIC_PIN IO_PORTA_08
#define MIC_CH  AD_CH_PA8

/********** 幻彩灯输出口 初始化*****************/
/********** 幻彩灯输出口 初始化*****************/

const struct ledc_platform_data ledc_data = {
    .index = 0,       //控制器号
    .port = LEDC_PIN, //输出引脚
    .idle_level = 1,  //当前帧的空闲电平，0：低电平， 1：高电平
    .out_inv = 1,     //起始电平，0：高电平开始， 1：低电平开始
    .bit_inv =
        1, //取数据时高低位镜像，0：不镜像，1：8位镜像，2:16位镜像，3:32位镜像
    .t_unit = t_42ns, //时间单位
    .t1h_cnt = 21,    //1码的高电平时间 = t1h_cnt * t_unit;21*42=882
    .t1l_cnt = 7,     //1码的低电平时间 = t1l_cnt * t_unit;7*42=294
    .t0h_cnt = 8,     //0码的高电平时间 = t0h_cnt * t_unit;8*42=336
    .t0l_cnt = 30,    //0码的低电平时间 = t0l_cnt * t_unit;*/30*42=1260

    .t_rest_cnt = 20000, //复位信号时间 = t_rest_cnt * t_unit;20000*42=840000
    .cbfun = NULL,       //中断回调函数
};

void led_state_init(void)
{
    ledc_init(&ledc_data);
}

/********** 七彩灯输出口 初始化*****************/
/********** 七彩灯输出口 初始化*****************/
void led_gpio_init(void)
{

    gpio_set_die(_R_PIN, 1);
    gpio_direction_output(_R_PIN, 0);

    gpio_set_die(_G_PIN, 1);
    gpio_direction_output(_G_PIN, 0);

    gpio_set_die(_B_PIN, 1);
    gpio_direction_output(_B_PIN, 0);

    gpio_set_die(_C_PIN, 1);
    gpio_direction_output(_C_PIN, 0);
}

void led_pwm_init(void)
{
    // R
    struct pwm_platform_data pwm_p_data;
    pwm_p_data.pwm_aligned_mode = pwm_edge_aligned; //边沿对齐
    pwm_p_data.pwm_ch_num = pwm_ch0;                //通道号
    pwm_p_data.frequency = 1000;                    //1KHz
    pwm_p_data.duty = 0;                            //上电输出0%占空比
    pwm_p_data.h_pin = _R_PIN;                      //任意引脚
    pwm_p_data.l_pin = -1;                          //任意引脚,不需要就填-1
    pwm_p_data.complementary_en =
        0; //两个引脚的波形, 0: 同步,  1: 互补，互补波形的占空比体现在H引脚上
    mcpwm_init(&pwm_p_data);
    // G
    pwm_p_data.pwm_aligned_mode = pwm_edge_aligned; //边沿对齐
    pwm_p_data.pwm_ch_num = pwm_ch2;                //通道号
    pwm_p_data.frequency = 1000;                    //1KHz
    pwm_p_data.duty = 0;                            //上电输出0%占空比
    pwm_p_data.h_pin = _G_PIN;                      //任意引脚
    pwm_p_data.l_pin = -1;                          //任意引脚,不需要就填-1
    pwm_p_data.complementary_en =
        0; //两个引脚的波形, 0: 同步,  1: 互补，互补波形的占空比体现在H引脚上
    mcpwm_init(&pwm_p_data);
    // B
    pwm_p_data.pwm_aligned_mode = pwm_edge_aligned; //边沿对齐
    pwm_p_data.pwm_ch_num = pwm_ch1;                //通道号
    pwm_p_data.frequency = 1000;                    //1KHz
    pwm_p_data.duty = 0;                            //上电输出0%占空比
    pwm_p_data.h_pin = _B_PIN;                      //任意引脚
    pwm_p_data.l_pin = -1;                          //任意引脚,不需要就填-1
    pwm_p_data.complementary_en =
        0; //两个引脚的波形, 0: 同步,  1: 互补，互补波形的占空比体现在H引脚上
    mcpwm_init(&pwm_p_data);
    // W
    pwm_p_data.pwm_aligned_mode = pwm_edge_aligned; //边沿对齐
    pwm_p_data.pwm_ch_num = pwm_ch3;                //通道号
    pwm_p_data.frequency = 1000;                    //1KHz
    pwm_p_data.duty = 0;                            //上电输出0%占空比
    pwm_p_data.h_pin = _C_PIN;                      //任意引脚
    pwm_p_data.l_pin = -1;                          //任意引脚,不需要就填-1
    pwm_p_data.complementary_en =
        0; //两个引脚的波形, 0: 同步,  1: 互补，互补波形的占空比体现在H引脚上
    mcpwm_init(&pwm_p_data);
}

/*********************************mic脚IO口初始化***************************************************************/

void mic_gpio_init()
{

    adc_add_sample_ch(MIC_CH); //注意：初始化AD_KEY之前，先初始化ADC
    gpio_set_die(MIC_PIN, 0);
    gpio_set_direction(MIC_PIN, 1);
    gpio_set_pull_down(MIC_PIN, 0);
}

u16 check_mic_adc(void)
{
    return adc_get_value(MIC_CH);
}

//PWM控制函数
void fc_rgbw_driver(u8 r, u8 g, u8 b, u8 w)
{
    // 按通道缓存上次占空比；值不变就不重写 MCPWM，避免运行中重复写同值导致输出抖动
    static int last_duty[4] = {-1, -1, -1, -1};
    u16 duty[4] = {
        (u16)((u32)r * 10000 / 255),
        (u16)((u32)b * 10000 / 255),
        (u16)((u32)g * 10000 / 255),
        (u16)((u32)w * 10000 / 255),
    };
    static const pwm_ch_num_type ch[4] = {pwm_ch0, pwm_ch1, pwm_ch2, pwm_ch3};
    u8 i;

    for (i = 0; i < 4; i++) {
        // 只有占空比变化时才写硬件
        if (duty[i] != last_duty[i]) {
            mcpwm_set_duty(ch[i], duty[i]);
            last_duty[i] = duty[i];
        }
    }
}
