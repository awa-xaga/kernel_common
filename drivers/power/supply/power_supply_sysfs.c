// SPDX-License-Identifier: GPL-2.0-only
/*
 *  Sysfs interface for the universal power supply monitor class
 *
 *  Copyright © 2007  David Woodhouse <dwmw2@infradead.org>
 *  Copyright © 2007  Anton Vorontsov <cbou@mail.ru>
 *  Copyright © 2004  Szabolcs Gyurko
 *  Copyright © 2003  Ian Molton <spyro@f2s.com>
 *
 *  Modified: 2004, Oct     Szabolcs Gyurko
 */

#include <linux/ctype.h>
#include <linux/device.h>
#include <linux/power_supply.h>
#include <linux/slab.h>
#include <linux/stat.h>

#include "power_supply.h"

#define MAX_PROP_NAME_LEN 30

struct power_supply_attr {
	const char *prop_name;
	char attr_name[MAX_PROP_NAME_LEN + 1];
	struct device_attribute dev_attr;
	const char * const *text_values;
	int text_values_len;
};

#define _POWER_SUPPLY_ATTR_NAMED(_prop, _attr, _text, _len)	\
[POWER_SUPPLY_PROP_ ## _prop] =				\
{								\
	.prop_name = #_prop,					\
	.attr_name = #_attr "\0",				\
	.text_values = _text,					\
	.text_values_len = _len,				\
}

#define POWER_SUPPLY_ATTR(_name) \
	_POWER_SUPPLY_ATTR_NAMED(_name, _name, NULL, 0)
#define POWER_SUPPLY_ATTR_NAMED(_prop, _attr) \
	_POWER_SUPPLY_ATTR_NAMED(_prop, _attr, NULL, 0)
#define POWER_SUPPLY_ENUM_ATTR(_name) \
	_POWER_SUPPLY_ATTR_NAMED(_name, _name, POWER_SUPPLY_ ## _name ## _TEXT, \
				 ARRAY_SIZE(POWER_SUPPLY_ ## _name ## _TEXT))
#define POWER_SUPPLY_ENUM_ATTR_NAMED(_prop, _attr, _text) \
	_POWER_SUPPLY_ATTR_NAMED(_prop, _attr, _text, ARRAY_SIZE(_text))

static const char * const POWER_SUPPLY_TYPE_TEXT[] = {
	[POWER_SUPPLY_TYPE_UNKNOWN]		= "Unknown",
	[POWER_SUPPLY_TYPE_BATTERY]		= "Battery",
	[POWER_SUPPLY_TYPE_UPS]			= "UPS",
	[POWER_SUPPLY_TYPE_MAINS]		= "Mains",
	[POWER_SUPPLY_TYPE_USB]			= "USB",
	[POWER_SUPPLY_TYPE_USB_DCP]		= "USB_DCP",
	[POWER_SUPPLY_TYPE_USB_CDP]		= "USB_CDP",
	[POWER_SUPPLY_TYPE_USB_ACA]		= "USB_ACA",
	[POWER_SUPPLY_TYPE_USB_TYPE_C]		= "USB_C",
	[POWER_SUPPLY_TYPE_USB_PD]		= "USB_PD",
	[POWER_SUPPLY_TYPE_USB_PD_DRP]		= "USB_PD_DRP",
	[POWER_SUPPLY_TYPE_APPLE_BRICK_ID]	= "BrickID",
	[POWER_SUPPLY_TYPE_WIRELESS]		= "Wireless",
	/*
	 * Values 13..19 are unused; keep them non-NULL for sysfs readers.
	 */
	[13] = "Unknown", [14] = "Unknown", [15] = "Unknown",
	[16] = "Unknown", [17] = "Unknown", [18] = "Unknown",
	[19] = "Unknown",
	[POWER_SUPPLY_TYPE_USB_HVDCP]		= "USB_HVDCP",
	[POWER_SUPPLY_TYPE_USB_HVDCP_3]		= "USB_HVDCP_3",
	[POWER_SUPPLY_TYPE_USB_HVDCP_3P5]	= "USB_HVDCP_3P5",
	[POWER_SUPPLY_TYPE_USB_FLOAT]		= "USB_FLOAT",
	[POWER_SUPPLY_TYPE_BMS]			= "BMS",
	[POWER_SUPPLY_TYPE_PARALLEL]		= "Parallel",
	[POWER_SUPPLY_TYPE_MAIN]		= "Main",
	[POWER_SUPPLY_TYPE_WIPOWER]		= "Wipower",
	[POWER_SUPPLY_TYPE_UFP]			= "USB_C_UFP",
	[POWER_SUPPLY_TYPE_DFP]			= "USB_C_DFP",
	[POWER_SUPPLY_TYPE_CHARGE_PUMP]		= "Charge_Pump",
	[POWER_SUPPLY_TYPE_DASH]		= "DASH",
};

static const char * const POWER_SUPPLY_USB_TYPE_TEXT[] = {
	[POWER_SUPPLY_USB_TYPE_UNKNOWN]		= "Unknown",
	[POWER_SUPPLY_USB_TYPE_SDP]		= "SDP",
	[POWER_SUPPLY_USB_TYPE_DCP]		= "DCP",
	[POWER_SUPPLY_USB_TYPE_CDP]		= "CDP",
	[POWER_SUPPLY_USB_TYPE_ACA]		= "ACA",
	[POWER_SUPPLY_USB_TYPE_C]		= "C",
	[POWER_SUPPLY_USB_TYPE_PD]		= "PD",
	[POWER_SUPPLY_USB_TYPE_PD_DRP]		= "PD_DRP",
	[POWER_SUPPLY_USB_TYPE_PD_PPS]		= "PD_PPS",
	[POWER_SUPPLY_USB_TYPE_APPLE_BRICK_ID]	= "BrickID",
};

static const char * const POWER_SUPPLY_STATUS_TEXT[] = {
	[POWER_SUPPLY_STATUS_UNKNOWN]		= "Unknown",
	[POWER_SUPPLY_STATUS_CHARGING]		= "Charging",
	[POWER_SUPPLY_STATUS_DISCHARGING]	= "Discharging",
	[POWER_SUPPLY_STATUS_NOT_CHARGING]	= "Not charging",
	[POWER_SUPPLY_STATUS_FULL]		= "Full",
};

static const char * const POWER_SUPPLY_CHARGE_TYPE_TEXT[] = {
	[POWER_SUPPLY_CHARGE_TYPE_UNKNOWN]	= "Unknown",
	[POWER_SUPPLY_CHARGE_TYPE_NONE]		= "N/A",
	[POWER_SUPPLY_CHARGE_TYPE_TRICKLE]	= "Trickle",
	[POWER_SUPPLY_CHARGE_TYPE_FAST]		= "Fast",
	[POWER_SUPPLY_CHARGE_TYPE_STANDARD]	= "Standard",
	[POWER_SUPPLY_CHARGE_TYPE_ADAPTIVE]	= "Adaptive",
	[POWER_SUPPLY_CHARGE_TYPE_CUSTOM]	= "Custom",
	[POWER_SUPPLY_CHARGE_TYPE_LONGLIFE]	= "Long Life",
	[POWER_SUPPLY_CHARGE_TYPE_TAPER_EXT]	= "Taper",
};

static const char * const POWER_SUPPLY_HEALTH_TEXT[] = {
	[POWER_SUPPLY_HEALTH_UNKNOWN]		    = "Unknown",
	[POWER_SUPPLY_HEALTH_GOOD]		    = "Good",
	[POWER_SUPPLY_HEALTH_OVERHEAT]		    = "Overheat",
	[POWER_SUPPLY_HEALTH_DEAD]		    = "Dead",
	[POWER_SUPPLY_HEALTH_OVERVOLTAGE]	    = "Over voltage",
	[POWER_SUPPLY_HEALTH_UNSPEC_FAILURE]	    = "Unspecified failure",
	[POWER_SUPPLY_HEALTH_COLD]		    = "Cold",
	[POWER_SUPPLY_HEALTH_WATCHDOG_TIMER_EXPIRE] = "Watchdog timer expire",
	[POWER_SUPPLY_HEALTH_SAFETY_TIMER_EXPIRE]   = "Safety timer expire",
	[POWER_SUPPLY_HEALTH_OVERCURRENT]	    = "Over current",
	[POWER_SUPPLY_HEALTH_CALIBRATION_REQUIRED]  = "Calibration required",
	[POWER_SUPPLY_HEALTH_WARM]		    = "Warm",
	[POWER_SUPPLY_HEALTH_COOL]		    = "Cool",
	[POWER_SUPPLY_HEALTH_HOT]		    = "Hot",
};

static const char * const POWER_SUPPLY_TECHNOLOGY_TEXT[] = {
	[POWER_SUPPLY_TECHNOLOGY_UNKNOWN]	= "Unknown",
	[POWER_SUPPLY_TECHNOLOGY_NiMH]		= "NiMH",
	[POWER_SUPPLY_TECHNOLOGY_LION]		= "Li-ion",
	[POWER_SUPPLY_TECHNOLOGY_LIPO]		= "Li-poly",
	[POWER_SUPPLY_TECHNOLOGY_LiFe]		= "LiFe",
	[POWER_SUPPLY_TECHNOLOGY_NiCd]		= "NiCd",
	[POWER_SUPPLY_TECHNOLOGY_LiMn]		= "LiMn",
};

static const char * const POWER_SUPPLY_CAPACITY_LEVEL_TEXT[] = {
	[POWER_SUPPLY_CAPACITY_LEVEL_UNKNOWN]	= "Unknown",
	[POWER_SUPPLY_CAPACITY_LEVEL_CRITICAL]	= "Critical",
	[POWER_SUPPLY_CAPACITY_LEVEL_LOW]	= "Low",
	[POWER_SUPPLY_CAPACITY_LEVEL_NORMAL]	= "Normal",
	[POWER_SUPPLY_CAPACITY_LEVEL_HIGH]	= "High",
	[POWER_SUPPLY_CAPACITY_LEVEL_FULL]	= "Full",
};

static const char * const POWER_SUPPLY_SCOPE_TEXT[] = {
	[POWER_SUPPLY_SCOPE_UNKNOWN]	= "Unknown",
	[POWER_SUPPLY_SCOPE_SYSTEM]	= "System",
	[POWER_SUPPLY_SCOPE_DEVICE]	= "Device",
};

static const char * const POWER_SUPPLY_TYPEC_MODE_TEXT[] = {
	"Nothing attached",
	"Sink attached",
	"Powered cable w/ sink",
	"Debug Accessory",
	"Audio Adapter",
	"Powered cable w/o sink",
	"Source attached (default current)",
	"Source attached (medium current)",
	"Source attached (high current)",
	"Non compliant",
};

static const char * const POWER_SUPPLY_TYPEC_POWER_ROLE_TEXT[] = {
	"none",
	"dual power role",
	"sink",
	"source",
};

static const char * const POWER_SUPPLY_TYPEC_SRC_RP_TEXT[] = {
	"Rp-Default",
	"Rp-1.5A",
	"Rp-3A",
};

static const char * const POWER_SUPPLY_TYPEC_CC_ORIENTATION_TEXT[] = {
	"Unknown",
	"cc1",
	"cc2",
};

static struct power_supply_attr power_supply_attrs[] = {
	/* Properties of type `int' */
	POWER_SUPPLY_ENUM_ATTR(STATUS),
	POWER_SUPPLY_ATTR_NAMED(SET_ALLOW_READ_EXTERN_FG_IIC, set_allow_read_extern_fg_iic),
	POWER_SUPPLY_ATTR_NAMED(CC_TO_CV_POINT, cc_to_cv_point),
	POWER_SUPPLY_ATTR_NAMED(CHG_PROTECT_STATUS, chg_protect_status),
	POWER_SUPPLY_ATTR_NAMED(FASTCHG_STATUS, fastchg_status),
	POWER_SUPPLY_ATTR_NAMED(FASTCHG_STARTING, fastchg_starting),
	POWER_SUPPLY_ATTR_NAMED(CUTOFF_VOLT_WITH_CHARGER, cutoff_volt_with_charger),
	POWER_SUPPLY_ATTR_NAMED(UPDATE_LCD_IS_OFF, update_lcd_is_off),
	POWER_SUPPLY_ATTR_NAMED(CHECK_USB_UNPLUG, check_usb_unplug),
	POWER_SUPPLY_ATTR_NAMED(OTG_SWITCH, otg_switch),
	POWER_SUPPLY_ATTR_NAMED(HW_DETECT, hw_detect),
	POWER_SUPPLY_ATTR_NAMED(SWITCH_DASH, switch_dash),
	POWER_SUPPLY_ATTR_NAMED(NOTIFY_CHARGER_SET_PARAMETER, notify_charger_set_parameter),
	POWER_SUPPLY_ATTR_NAMED(FG_CAPACITY, fg_capacity),
	POWER_SUPPLY_ATTR_NAMED(FG_VOLTAGE_NOW, fg_voltage_now),
	POWER_SUPPLY_ATTR_NAMED(FG_CURRENT_NOW, fg_current_now),
	POWER_SUPPLY_ATTR_NAMED(IS_AGING_TEST, is_aging_test),
	POWER_SUPPLY_ATTR_NAMED(CONNECT_DISABLE, connect_disable),
	POWER_SUPPLY_ATTR_NAMED(CONNECTER_TEMP, connecter_temp),
	POWER_SUPPLY_ATTR_NAMED(BQ_SOC, bq_soc),
	POWER_SUPPLY_ENUM_ATTR_NAMED(OEM_TYPEC_CC_ORIENTATION, oem_cc_orientation, POWER_SUPPLY_TYPEC_CC_ORIENTATION_TEXT),
	POWER_SUPPLY_ENUM_ATTR(CHARGE_TYPE),
	POWER_SUPPLY_ENUM_ATTR(HEALTH),
	POWER_SUPPLY_ATTR_NAMED(PRESENT, present),
	POWER_SUPPLY_ATTR_NAMED(ONLINE, online),
	POWER_SUPPLY_ATTR_NAMED(AUTHENTIC, authentic),
	POWER_SUPPLY_ENUM_ATTR(TECHNOLOGY),
	POWER_SUPPLY_ATTR_NAMED(CYCLE_COUNT, cycle_count),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_MAX, voltage_max),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_MIN, voltage_min),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_MAX_DESIGN, voltage_max_design),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_MIN_DESIGN, voltage_min_design),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_NOW, voltage_now),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_AVG, voltage_avg),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_OCV, voltage_ocv),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_BOOT, voltage_boot),
	POWER_SUPPLY_ATTR_NAMED(CURRENT_MAX, current_max),
	POWER_SUPPLY_ATTR_NAMED(CURRENT_NOW, current_now),
	POWER_SUPPLY_ATTR_NAMED(CURRENT_AVG, current_avg),
	POWER_SUPPLY_ATTR_NAMED(CURRENT_BOOT, current_boot),
	POWER_SUPPLY_ATTR_NAMED(POWER_NOW, power_now),
	POWER_SUPPLY_ATTR_NAMED(POWER_AVG, power_avg),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_FULL_DESIGN, charge_full_design),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_EMPTY_DESIGN, charge_empty_design),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_FULL, charge_full),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_EMPTY, charge_empty),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_NOW, charge_now),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_AVG, charge_avg),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_COUNTER, charge_counter),
	POWER_SUPPLY_ATTR_NAMED(CONSTANT_CHARGE_CURRENT, constant_charge_current),
	POWER_SUPPLY_ATTR_NAMED(CONSTANT_CHARGE_CURRENT_MAX, constant_charge_current_max),
	POWER_SUPPLY_ATTR_NAMED(CONSTANT_CHARGE_VOLTAGE, constant_charge_voltage),
	POWER_SUPPLY_ATTR_NAMED(CONSTANT_CHARGE_VOLTAGE_MAX, constant_charge_voltage_max),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_CONTROL_LIMIT, charge_control_limit),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_CONTROL_LIMIT_MAX, charge_control_limit_max),
	POWER_SUPPLY_ATTR_NAMED(INPUT_CURRENT_LIMIT, input_current_limit),
	POWER_SUPPLY_ATTR_NAMED(ENERGY_FULL_DESIGN, energy_full_design),
	POWER_SUPPLY_ATTR_NAMED(ENERGY_EMPTY_DESIGN, energy_empty_design),
	POWER_SUPPLY_ATTR_NAMED(ENERGY_FULL, energy_full),
	POWER_SUPPLY_ATTR_NAMED(ENERGY_EMPTY, energy_empty),
	POWER_SUPPLY_ATTR_NAMED(ENERGY_NOW, energy_now),
	POWER_SUPPLY_ATTR_NAMED(ENERGY_AVG, energy_avg),
	POWER_SUPPLY_ATTR_NAMED(CAPACITY, capacity),
	POWER_SUPPLY_ATTR_NAMED(CAPACITY_ALERT_MIN, capacity_alert_min),
	POWER_SUPPLY_ATTR_NAMED(CAPACITY_ALERT_MAX, capacity_alert_max),
	POWER_SUPPLY_ENUM_ATTR(CAPACITY_LEVEL),
	POWER_SUPPLY_ATTR_NAMED(TEMP, temp),
	POWER_SUPPLY_ATTR_NAMED(TEMP_MAX, temp_max),
	POWER_SUPPLY_ATTR_NAMED(TEMP_MIN, temp_min),
	POWER_SUPPLY_ATTR_NAMED(TEMP_ALERT_MIN, temp_alert_min),
	POWER_SUPPLY_ATTR_NAMED(TEMP_ALERT_MAX, temp_alert_max),
	POWER_SUPPLY_ATTR_NAMED(TEMP_AMBIENT, temp_ambient),
	POWER_SUPPLY_ATTR_NAMED(TEMP_AMBIENT_ALERT_MIN, temp_ambient_alert_min),
	POWER_SUPPLY_ATTR_NAMED(TEMP_AMBIENT_ALERT_MAX, temp_ambient_alert_max),
	POWER_SUPPLY_ATTR_NAMED(TIME_TO_EMPTY_NOW, time_to_empty_now),
	POWER_SUPPLY_ATTR_NAMED(TIME_TO_EMPTY_AVG, time_to_empty_avg),
	POWER_SUPPLY_ATTR_NAMED(TIME_TO_FULL_NOW, time_to_full_now),
	POWER_SUPPLY_ATTR_NAMED(TIME_TO_FULL_AVG, time_to_full_avg),
	POWER_SUPPLY_ENUM_ATTR(TYPE),
	POWER_SUPPLY_ATTR_NAMED(USB_TYPE, usb_type),
	POWER_SUPPLY_ENUM_ATTR(SCOPE),
	POWER_SUPPLY_ATTR_NAMED(PRECHARGE_CURRENT, precharge_current),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_TERM_CURRENT, charge_term_current),
	POWER_SUPPLY_ATTR_NAMED(CALIBRATE, calibrate),
	POWER_SUPPLY_ATTR_NAMED(USB_HC, usb_hc),
	POWER_SUPPLY_ATTR_NAMED(USB_OTG, usb_otg),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_ENABLED, charge_enabled),
	POWER_SUPPLY_ATTR_NAMED(SET_SHIP_MODE, set_ship_mode),
	POWER_SUPPLY_ENUM_ATTR_NAMED(REAL_TYPE, real_type, POWER_SUPPLY_TYPE_TEXT),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_NOW_RAW, charge_now_raw),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_NOW_ERROR, charge_now_error),
	POWER_SUPPLY_ATTR_NAMED(CAPACITY_RAW, capacity_raw),
	POWER_SUPPLY_ATTR_NAMED(BATTERY_CHARGING_ENABLED, battery_charging_enabled),
	POWER_SUPPLY_ATTR_NAMED(CHARGING_ENABLED, charging_enabled),
	POWER_SUPPLY_ATTR_NAMED(STEP_CHARGING_ENABLED, step_charging_enabled),
	POWER_SUPPLY_ATTR_NAMED(STEP_CHARGING_STEP, step_charging_step),
	POWER_SUPPLY_ATTR_NAMED(PIN_ENABLED, pin_enabled),
	POWER_SUPPLY_ATTR_NAMED(INPUT_SUSPEND, input_suspend),
	POWER_SUPPLY_ATTR_NAMED(INPUT_VOLTAGE_REGULATION, input_voltage_regulation),
	POWER_SUPPLY_ATTR_NAMED(INPUT_CURRENT_MAX, input_current_max),
	POWER_SUPPLY_ATTR_NAMED(INPUT_CURRENT_TRIM, input_current_trim),
	POWER_SUPPLY_ATTR_NAMED(INPUT_CURRENT_SETTLED, input_current_settled),
	POWER_SUPPLY_ATTR_NAMED(INPUT_VOLTAGE_SETTLED, input_voltage_settled),
	POWER_SUPPLY_ATTR_NAMED(VCHG_LOOP_DBC_BYPASS, bypass_vchg_loop_debouncer),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_COUNTER_SHADOW, charge_counter_shadow),
	POWER_SUPPLY_ATTR_NAMED(HI_POWER, hi_power),
	POWER_SUPPLY_ATTR_NAMED(LOW_POWER, low_power),
	POWER_SUPPLY_ATTR_NAMED(COOL_TEMP, temp_cool),
	POWER_SUPPLY_ATTR_NAMED(WARM_TEMP, temp_warm),
	POWER_SUPPLY_ATTR_NAMED(COLD_TEMP, temp_cold),
	POWER_SUPPLY_ATTR_NAMED(HOT_TEMP, temp_hot),
	POWER_SUPPLY_ATTR_NAMED(SYSTEM_TEMP_LEVEL, system_temp_level),
	POWER_SUPPLY_ATTR_NAMED(BATTERY_HEALTH, battery_health),
	POWER_SUPPLY_ATTR_NAMED(OP_DISABLE_CHARGE, op_disable_charge),
	POWER_SUPPLY_ATTR_NAMED(REMAINING_CAPACITY, remaining_capacity),
	POWER_SUPPLY_ATTR_NAMED(RESISTANCE, resistance),
	POWER_SUPPLY_ATTR_NAMED(RESISTANCE_CAPACITIVE, resistance_capacitive),
	POWER_SUPPLY_ATTR_NAMED(RESISTANCE_ID, resistance_id),
	POWER_SUPPLY_ATTR_NAMED(RESISTANCE_NOW, resistance_now),
	POWER_SUPPLY_ATTR_NAMED(FLASH_CURRENT_MAX, flash_current_max),
	POWER_SUPPLY_ATTR_NAMED(UPDATE_NOW, update_now),
	POWER_SUPPLY_ATTR_NAMED(ESR_COUNT, esr_count),
	POWER_SUPPLY_ATTR_NAMED(BUCK_FREQ, buck_freq),
	POWER_SUPPLY_ATTR_NAMED(BOOST_CURRENT, boost_current),
	POWER_SUPPLY_ATTR_NAMED(SAFETY_TIMER_ENABLE, safety_timer_enabled),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_DONE, charge_done),
	POWER_SUPPLY_ATTR_NAMED(FLASH_ACTIVE, flash_active),
	POWER_SUPPLY_ATTR_NAMED(FLASH_TRIGGER, flash_trigger),
	POWER_SUPPLY_ATTR_NAMED(FORCE_TLIM, force_tlim),
	POWER_SUPPLY_ATTR_NAMED(DP_DM, dp_dm),
	POWER_SUPPLY_ATTR_NAMED(INPUT_CURRENT_LIMITED, input_current_limited),
	POWER_SUPPLY_ATTR_NAMED(INPUT_CURRENT_NOW, input_current_now),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_QNOVO_ENABLE, charge_qnovo_enable),
	POWER_SUPPLY_ATTR_NAMED(CURRENT_QNOVO, current_qnovo),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_QNOVO, voltage_qnovo),
	POWER_SUPPLY_ATTR_NAMED(RERUN_AICL, rerun_aicl),
	POWER_SUPPLY_ATTR_NAMED(CYCLE_COUNT_ID, cycle_count_id),
	POWER_SUPPLY_ATTR_NAMED(SAFETY_TIMER_EXPIRED, safety_timer_expired),
	POWER_SUPPLY_ATTR_NAMED(RESTRICTED_CHARGING, restricted_charging),
	POWER_SUPPLY_ATTR_NAMED(CURRENT_CAPABILITY, current_capability),
	POWER_SUPPLY_ENUM_ATTR_NAMED(TYPEC_MODE, typec_mode, POWER_SUPPLY_TYPEC_MODE_TEXT),
	POWER_SUPPLY_ATTR_NAMED(TYPEC_CC_ORIENTATION, typec_cc_orientation),
	POWER_SUPPLY_ENUM_ATTR_NAMED(TYPEC_POWER_ROLE, typec_power_role, POWER_SUPPLY_TYPEC_POWER_ROLE_TEXT),
	POWER_SUPPLY_ENUM_ATTR_NAMED(TYPEC_SRC_RP, typec_src_rp, POWER_SUPPLY_TYPEC_SRC_RP_TEXT),
	POWER_SUPPLY_ATTR_NAMED(PD_ALLOWED, pd_allowed),
	POWER_SUPPLY_ATTR_NAMED(PD_ACTIVE, pd_active),
	POWER_SUPPLY_ATTR_NAMED(PD_IN_HARD_RESET, pd_in_hard_reset),
	POWER_SUPPLY_ATTR_NAMED(PD_CURRENT_MAX, pd_current_max),
	POWER_SUPPLY_ATTR_NAMED(PD_USB_SUSPEND_SUPPORTED, pd_usb_suspend_supported),
	POWER_SUPPLY_ATTR_NAMED(CHARGER_TEMP, charger_temp),
	POWER_SUPPLY_ATTR_NAMED(CHARGER_TEMP_MAX, charger_temp_max),
	POWER_SUPPLY_ATTR_NAMED(PARALLEL_DISABLE, parallel_disable),
	POWER_SUPPLY_ATTR_NAMED(PE_START, pe_start),
	POWER_SUPPLY_ATTR_NAMED(SOC_REPORTING_READY, soc_reporting_ready),
	POWER_SUPPLY_ATTR_NAMED(DEBUG_BATTERY, debug_battery),
	POWER_SUPPLY_ATTR_NAMED(FCC_DELTA, fcc_delta),
	POWER_SUPPLY_ATTR_NAMED(ICL_REDUCTION, icl_reduction),
	POWER_SUPPLY_ATTR_NAMED(PARALLEL_MODE, parallel_mode),
	POWER_SUPPLY_ENUM_ATTR_NAMED(DIE_HEALTH, die_health, POWER_SUPPLY_HEALTH_TEXT),
	POWER_SUPPLY_ENUM_ATTR_NAMED(CONNECTOR_HEALTH, connector_health, POWER_SUPPLY_HEALTH_TEXT),
	POWER_SUPPLY_ATTR_NAMED(CTM_CURRENT_MAX, ctm_current_max),
	POWER_SUPPLY_ATTR_NAMED(HW_CURRENT_MAX, hw_current_max),
	POWER_SUPPLY_ATTR_NAMED(PR_SWAP, pr_swap),
	POWER_SUPPLY_ATTR_NAMED(CC_STEP, cc_step),
	POWER_SUPPLY_ATTR_NAMED(CC_STEP_SEL, cc_step_sel),
	POWER_SUPPLY_ATTR_NAMED(SW_JEITA_ENABLED, sw_jeita_enabled),
	POWER_SUPPLY_ATTR_NAMED(PD_VOLTAGE_MAX, pd_voltage_max),
	POWER_SUPPLY_ATTR_NAMED(PD_VOLTAGE_MIN, pd_voltage_min),
	POWER_SUPPLY_ATTR_NAMED(SDP_CURRENT_MAX, sdp_current_max),
	POWER_SUPPLY_ATTR_NAMED(FG_RESET_CLOCK, fg_reset_clock),
	POWER_SUPPLY_ATTR_NAMED(CONNECTOR_TYPE, connector_type),
	POWER_SUPPLY_ATTR_NAMED(PARALLEL_BATFET_MODE, parallel_batfet_mode),
	POWER_SUPPLY_ATTR_NAMED(PARALLEL_FCC_MAX, parallel_fcc_max),
	POWER_SUPPLY_ATTR_NAMED(MIN_ICL, min_icl),
	POWER_SUPPLY_ATTR_NAMED(MOISTURE_DETECTED, moisture_detected),
	POWER_SUPPLY_ATTR_NAMED(BATT_PROFILE_VERSION, batt_profile_version),
	POWER_SUPPLY_ATTR_NAMED(BATT_FULL_CURRENT, batt_full_current),
	POWER_SUPPLY_ATTR_NAMED(RECHARGE_SOC, recharge_soc),
	POWER_SUPPLY_ATTR_NAMED(HVDCP_OPTI_ALLOWED, hvdcp_opti_allowed),
	POWER_SUPPLY_ATTR_NAMED(SMB_EN_MODE, smb_en_mode),
	POWER_SUPPLY_ATTR_NAMED(SMB_EN_REASON, smb_en_reason),
	POWER_SUPPLY_ATTR_NAMED(ESR_ACTUAL, esr_actual),
	POWER_SUPPLY_ATTR_NAMED(ESR_NOMINAL, esr_nominal),
	POWER_SUPPLY_ATTR_NAMED(SOH, soh),
	POWER_SUPPLY_ATTR_NAMED(CLEAR_SOH, clear_soh),
	POWER_SUPPLY_ATTR_NAMED(FORCE_RECHARGE, force_recharge),
	POWER_SUPPLY_ATTR_NAMED(FCC_STEPPER_ENABLE, fcc_stepper_enable),
	POWER_SUPPLY_ATTR_NAMED(TOGGLE_STAT, toggle_stat),
	POWER_SUPPLY_ATTR_NAMED(MAIN_FCC_MAX, main_fcc_max),
	POWER_SUPPLY_ATTR_NAMED(FG_RESET, fg_reset),
	POWER_SUPPLY_ATTR_NAMED(QC_OPTI_DISABLE, qc_opti_disable),
	POWER_SUPPLY_ATTR_NAMED(CC_SOC, cc_soc),
	POWER_SUPPLY_ATTR_NAMED(BATT_AGE_LEVEL, batt_age_level),
	POWER_SUPPLY_ATTR_NAMED(SCALE_MODE_EN, scale_mode_en),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_VPH, voltage_vph),
	POWER_SUPPLY_ATTR_NAMED(CHIP_VERSION, chip_version),
	POWER_SUPPLY_ATTR_NAMED(THERM_ICL_LIMIT, therm_icl_limit),
	POWER_SUPPLY_ATTR_NAMED(DC_RESET, dc_reset),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_MAX_LIMIT, voltage_max_limit),
	POWER_SUPPLY_ATTR_NAMED(REAL_CAPACITY, real_capacity),
	POWER_SUPPLY_ATTR_NAMED(FORCE_MAIN_ICL, force_main_icl),
	POWER_SUPPLY_ATTR_NAMED(FORCE_MAIN_FCC, force_main_fcc),
	POWER_SUPPLY_ATTR_NAMED(COMP_CLAMP_LEVEL, comp_clamp_level),
	POWER_SUPPLY_ATTR_NAMED(ADAPTER_CC_MODE, adapter_cc_mode),
	POWER_SUPPLY_ENUM_ATTR_NAMED(SKIN_HEALTH, skin_health, POWER_SUPPLY_HEALTH_TEXT),
	POWER_SUPPLY_ATTR_NAMED(AICL_DONE, aicl_done),
	POWER_SUPPLY_ATTR_NAMED(VOLTAGE_STEP, voltage_step),
	POWER_SUPPLY_ATTR_NAMED(APSD_RERUN, apsd_rerun),
	POWER_SUPPLY_ATTR_NAMED(APSD_TIMEOUT, apsd_timeout),
	POWER_SUPPLY_ATTR_NAMED(CP_STATUS1, cp_status1),
	POWER_SUPPLY_ATTR_NAMED(CP_STATUS2, cp_status2),
	POWER_SUPPLY_ATTR_NAMED(CP_ENABLE, cp_enable),
	POWER_SUPPLY_ATTR_NAMED(CP_SWITCHER_EN, cp_switcher_en),
	POWER_SUPPLY_ATTR_NAMED(CP_DIE_TEMP, cp_die_temp),
	POWER_SUPPLY_ATTR_NAMED(CP_ISNS, cp_isns),
	POWER_SUPPLY_ATTR_NAMED(CP_ISNS_SLAVE, cp_isns_slave),
	POWER_SUPPLY_ATTR_NAMED(CP_TOGGLE_SWITCHER, cp_toggle_switcher),
	POWER_SUPPLY_ATTR_NAMED(CP_IRQ_STATUS, cp_irq_status),
	POWER_SUPPLY_ATTR_NAMED(CP_ILIM, cp_ilim),
	POWER_SUPPLY_ATTR_NAMED(IRQ_STATUS, irq_status),
	POWER_SUPPLY_ATTR_NAMED(PARALLEL_OUTPUT_MODE, parallel_output_mode),
	POWER_SUPPLY_ATTR_NAMED(CC_TOGGLE_ENABLE, cc_toggle_enable),
	POWER_SUPPLY_ATTR_NAMED(FG_TYPE, fg_type),
	POWER_SUPPLY_ATTR_NAMED(CHARGER_STATUS, charger_status),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_COUNTER_EXT, charge_counter_ext),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_CONTROL_START_THRESHOLD, charge_control_start_threshold),
	POWER_SUPPLY_ATTR_NAMED(CHARGE_CONTROL_END_THRESHOLD, charge_control_end_threshold),
	POWER_SUPPLY_ATTR_NAMED(INPUT_VOLTAGE_LIMIT, input_voltage_limit),
	POWER_SUPPLY_ATTR_NAMED(INPUT_POWER_LIMIT, input_power_limit),
	POWER_SUPPLY_ATTR_NAMED(CAPACITY_ERROR_MARGIN, capacity_error_margin),
	POWER_SUPPLY_ATTR_NAMED(MANUFACTURE_YEAR, manufacture_year),
	POWER_SUPPLY_ATTR_NAMED(MANUFACTURE_MONTH, manufacture_month),
	POWER_SUPPLY_ATTR_NAMED(MANUFACTURE_DAY, manufacture_day),
	POWER_SUPPLY_ATTR_NAMED(MODEL_NAME, model_name),
	POWER_SUPPLY_ATTR_NAMED(MANUFACTURER, manufacturer),
	POWER_SUPPLY_ATTR_NAMED(BATTERY_TYPE, battery_type),
	POWER_SUPPLY_ATTR_NAMED(CYCLE_COUNTS, cycle_counts),
	POWER_SUPPLY_ATTR_NAMED(SERIAL_NUMBER, serial_number),
};

static struct attribute *
__power_supply_attrs[ARRAY_SIZE(power_supply_attrs) + 1];

static struct power_supply_attr *to_ps_attr(struct device_attribute *attr)
{
	return container_of(attr, struct power_supply_attr, dev_attr);
}

static enum power_supply_property dev_attr_psp(struct device_attribute *attr)
{
	return  to_ps_attr(attr) - power_supply_attrs;
}

static ssize_t power_supply_show_usb_type(struct device *dev,
					  const struct power_supply_desc *desc,
					  union power_supply_propval *value,
					  char *buf)
{
	enum power_supply_usb_type usb_type;
	ssize_t count = 0;
	bool match = false;
	int i;

	for (i = 0; i < desc->num_usb_types; ++i) {
		usb_type = desc->usb_types[i];

		if (value->intval == usb_type) {
			count += sprintf(buf + count, "[%s] ",
					 POWER_SUPPLY_USB_TYPE_TEXT[usb_type]);
			match = true;
		} else {
			count += sprintf(buf + count, "%s ",
					 POWER_SUPPLY_USB_TYPE_TEXT[usb_type]);
		}
	}

	if (!match) {
		dev_warn(dev, "driver reporting unsupported connected type\n");
		return -EINVAL;
	}

	if (count)
		buf[count - 1] = '\n';

	return count;
}

static ssize_t power_supply_show_property(struct device *dev,
					  struct device_attribute *attr,
					  char *buf) {
	ssize_t ret;
	struct power_supply *psy = dev_get_drvdata(dev);
	struct power_supply_attr *ps_attr = to_ps_attr(attr);
	enum power_supply_property psp = dev_attr_psp(attr);
	union power_supply_propval value;

	if (psp == POWER_SUPPLY_PROP_TYPE) {
		value.intval = psy->desc->type;
	} else {
		ret = power_supply_get_property(psy, psp, &value);

		if (ret < 0) {
			if (ret == -ENODATA)
				dev_dbg_ratelimited(dev,
					"driver has no data for `%s' property\n",
					attr->attr.name);
			else if (ret != -ENODEV && ret != -EAGAIN)
				dev_err_ratelimited(dev,
					"driver failed to report `%s' property: %zd\n",
					attr->attr.name, ret);
			return ret;
		}
	}

	if (ps_attr->text_values_len > 0 &&
	    value.intval < ps_attr->text_values_len && value.intval >= 0) {
		return sprintf(buf, "%s\n", ps_attr->text_values[value.intval]);
	}

	switch (psp) {
	case POWER_SUPPLY_PROP_USB_TYPE:
		ret = power_supply_show_usb_type(dev, psy->desc,
						&value, buf);
		break;
	case POWER_SUPPLY_PROP_MODEL_NAME ... POWER_SUPPLY_PROP_SERIAL_NUMBER:
		ret = sprintf(buf, "%s\n", value.strval);
		break;
	case POWER_SUPPLY_PROP_CHARGE_COUNTER_EXT:
		ret = sprintf(buf, "%lld\n", value.int64val);
		break;
	default:
		ret = sprintf(buf, "%d\n", value.intval);
	}

	return ret;
}

static ssize_t power_supply_store_property(struct device *dev,
					   struct device_attribute *attr,
					   const char *buf, size_t count) {
	ssize_t ret;
	struct power_supply *psy = dev_get_drvdata(dev);
	struct power_supply_attr *ps_attr = to_ps_attr(attr);
	enum power_supply_property psp = dev_attr_psp(attr);
	union power_supply_propval value;

	ret = -EINVAL;
	if (ps_attr->text_values_len > 0) {
		ret = __sysfs_match_string(ps_attr->text_values,
					   ps_attr->text_values_len, buf);
	}

	/*
	 * If no match was found, then check to see if it is an integer.
	 * Integer values are valid for enums in addition to the text value.
	 */
	if (ret < 0) {
		long long_val;

		ret = kstrtol(buf, 10, &long_val);
		if (ret < 0)
			return ret;

		ret = long_val;
	}

	value.intval = ret;

	ret = power_supply_set_property(psy, psp, &value);
	if (ret < 0)
		return ret;

	return count;
}

static umode_t power_supply_attr_is_visible(struct kobject *kobj,
					   struct attribute *attr,
					   int attrno)
{
	struct device *dev = kobj_to_dev(kobj);
	struct power_supply *psy = dev_get_drvdata(dev);
	umode_t mode = S_IRUSR | S_IRGRP | S_IROTH;
	int i;

	if (!power_supply_attrs[attrno].prop_name)
		return 0;

	if (attrno == POWER_SUPPLY_PROP_TYPE)
		return mode;

	for (i = 0; i < psy->desc->num_properties; i++) {
		int property = psy->desc->properties[i];

		if (property == attrno) {
			if (psy->desc->property_is_writeable &&
			    psy->desc->property_is_writeable(psy, property) > 0)
				mode |= S_IWUSR;

			return mode;
		}
	}

	return 0;
}

static const struct attribute_group power_supply_attr_group = {
	.attrs = __power_supply_attrs,
	.is_visible = power_supply_attr_is_visible,
};

static const struct attribute_group *power_supply_attr_groups[] = {
	&power_supply_attr_group,
	NULL,
};

static void str_to_lower(char *str)
{
	while (*str) {
		*str = tolower(*str);
		str++;
	}
}

void power_supply_init_attrs(struct device_type *dev_type)
{
	int i;

	dev_type->groups = power_supply_attr_groups;

	for (i = 0; i < ARRAY_SIZE(power_supply_attrs); i++) {
		struct device_attribute *attr;

		if (!power_supply_attrs[i].prop_name) {
			pr_warn("%s: Property %d skipped because it is missing from power_supply_attrs\n",
				__func__, i);
			sprintf(power_supply_attrs[i].attr_name, "_err_%d", i);
		} else {
			str_to_lower(power_supply_attrs[i].attr_name);
		}

		attr = &power_supply_attrs[i].dev_attr;

		attr->attr.name = power_supply_attrs[i].attr_name;
		attr->show = power_supply_show_property;
		attr->store = power_supply_store_property;
		__power_supply_attrs[i] = &attr->attr;
	}
}

static int add_prop_uevent(struct device *dev, struct kobj_uevent_env *env,
			   enum power_supply_property prop, char *prop_buf)
{
	int ret = 0;
	struct power_supply_attr *pwr_attr;
	struct device_attribute *dev_attr;
	char *line;

	pwr_attr = &power_supply_attrs[prop];
	dev_attr = &pwr_attr->dev_attr;

	ret = power_supply_show_property(dev, dev_attr, prop_buf);
	if (ret == -ENODEV || ret == -ENODATA) {
		/*
		 * When a battery is absent, we expect -ENODEV. Don't abort;
		 * send the uevent with at least the the PRESENT=0 property
		 */
		return 0;
	}

	if (ret < 0)
		return ret;

	line = strchr(prop_buf, '\n');
	if (line)
		*line = 0;

	return add_uevent_var(env, "POWER_SUPPLY_%s=%s",
			      pwr_attr->prop_name, prop_buf);
}

int power_supply_uevent(struct device *dev, struct kobj_uevent_env *env)
{
	struct power_supply *psy = dev_get_drvdata(dev);
	int ret = 0, j;
	char *prop_buf;

	if (!psy || !psy->desc) {
		dev_dbg(dev, "No power supply yet\n");
		return ret;
	}

	ret = add_uevent_var(env, "POWER_SUPPLY_NAME=%s", psy->desc->name);
	if (ret)
		return ret;

	prop_buf = (char *)get_zeroed_page(GFP_KERNEL);
	if (!prop_buf)
		return -ENOMEM;

	ret = add_prop_uevent(dev, env, POWER_SUPPLY_PROP_TYPE, prop_buf);
	if (ret)
		goto out;

	for (j = 0; j < psy->desc->num_properties; j++) {
		ret = add_prop_uevent(dev, env, psy->desc->properties[j],
				      prop_buf);
		if (ret)
			goto out;
	}

out:
	free_page((unsigned long)prop_buf);

	return ret;
}
