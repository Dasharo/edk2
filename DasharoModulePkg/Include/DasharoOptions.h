/** @file
Declarations for options of Dasharo system features

Copyright (c) 2023, 3mdeb Sp. z o.o. All rights reserved.<BR>
SPDX-License-Identifier: BSD-2-Clause-Patent

**/

#ifndef _DASHARO_OPTIONS_H_
#define _DASHARO_OPTIONS_H_

//
// Names of Dasharo-specific EFI variables in DasharoSystemFeaturesGuid
// namespace.
//

// Settings
#define DASHARO_VAR_BATTERY_BOOST                 L"BatteryBoost"
#define DASHARO_VAR_BATTERY_CONFIG                L"BatteryConfig"
#define DASHARO_VAR_BOOT_MANAGER_ENABLED          L"BootManagerEnabled"
#define DASHARO_VAR_CORE_ACTIVE_COUNT             L"CoreActiveCount"
#define DASHARO_VAR_CPU_THROTTLING_OFFSET         L"CpuThrottlingOffset"
#define DASHARO_VAR_CUSTOM_FAN_CURVE              L"CustomFanCurve"
#define DASHARO_VAR_DESCRIPTOR_WRITEABLE          L"DescriptorWriteable"
#define DASHARO_VAR_ME_REGION_WRITEABLE           L"MeRegionWriteable"
#define DASHARO_VAR_DGPU_PRESENT                  L"DGPUPresent"
#define DASHARO_VAR_DGPU_STATE                    L"DGPUState"
#define DASHARO_VAR_DISK_CAPSULES_BOOT            L"DiskCapsulesBoot"
#define DASHARO_VAR_ENABLE_CAMERA                 L"EnableCamera"
#define DASHARO_VAR_ENABLE_WIFI_BT                L"EnableWifiBt"
#define DASHARO_VAR_FAN_CURVE_OPTION              L"FanCurveOption"
#define DASHARO_VAR_FAN_CURVE_OPTION2             L"FanCurveOption2"
#define DASHARO_VAR_FIRMWARE_UPDATE_MODE_REQUEST  L"FirmwareUpdateModeRequest"
#define DASHARO_VAR_FIRMWARE_UPDATE_MODE_ACTIVE   L"FirmwareUpdateMode"
#define DASHARO_VAR_HYPER_THREADING               L"HyperThreading"
#define DASHARO_VAR_IBECC                         L"IBECC"
#define DASHARO_VAR_IOMMU_CONFIG                  L"IommuConfig"
#define DASHARO_VAR_LOCK_BIOS                     L"LockBios"
#define DASHARO_VAR_MEMORY_PROFILE                L"MemoryProfile"
#define DASHARO_VAR_ME_MODE                       L"MeMode"
#define DASHARO_VAR_NETWORK_BOOT                  L"NetworkBoot"
#define DASHARO_VAR_OPTION_ROM_POLICY             L"OptionRomPolicy"
#define DASHARO_VAR_PCIE_BIFURCATION              L"PcieBifurcation"
#define DASHARO_VAR_POWER_FAILURE_STATE           L"PowerFailureState"
#define DASHARO_VAR_PS2_CONTROLLER                L"Ps2Controller"
#define DASHARO_VAR_RENDER_STANDBY                L"RenderStandby"
#define DASHARO_VAR_RESIZEABLE_BARS_ENABLED       L"PCIeResizeableBarsEnabled"
#define DASHARO_VAR_SERIAL_REDIRECTION            L"SerialRedirection"
#define DASHARO_VAR_SERIAL_REDIRECTION2           L"SerialRedirection2"
#define DASHARO_VAR_SERIAL_PORT_ENABLE            L"SerialPortEnable"
#define DASHARO_VAR_SERIAL_PORT2_ENABLE           L"SerialPort2Enable"
#define DASHARO_VAR_SLEEP_TYPE                    L"SleepType"
#define DASHARO_VAR_SMALL_CORE_ACTIVE_COUNT       L"SmallCoreActiveCount"
#define DASHARO_VAR_SMM_BWP                       L"SmmBwp"
#define DASHARO_VAR_USB_MASS_STORAGE              L"UsbMassStorage"
#define DASHARO_VAR_USB_PORT_POWER                L"UsbPortPower"
#define DASHARO_VAR_USB_STACK                     L"UsbDriverStack"
#define DASHARO_VAR_WATCHDOG                      L"WatchdogConfig"
#define DASHARO_VAR_WATCHDOG_AVAILABLE            L"WatchdogAvailable"
#define DASHARO_VAR_STM                           L"STM"

// Other
#define DASHARO_VAR_SMBIOS_UUID  L"Type1UUID"
#define DASHARO_VAR_SMBIOS_SN    L"Type2SN"

#define DASHARO_VAR_QUIET_BOOT   L"QuietBoot"
#define DASHARO_VAR_FAST_BOOT    L"FastBoot"

//
// Expected attributes of firmware update mode (FUM) variables. A variable with
// any other attributes wasn't created by the firmware and must be ignored.
//
#define DASHARO_FUM_REQUEST_ATTRIBUTES  (EFI_VARIABLE_NON_VOLATILE |       \
                                         EFI_VARIABLE_BOOTSERVICE_ACCESS | \
                                         EFI_VARIABLE_RUNTIME_ACCESS)
#define DASHARO_FUM_ACTIVE_ATTRIBUTES   (EFI_VARIABLE_BOOTSERVICE_ACCESS | \
                                         EFI_VARIABLE_RUNTIME_ACCESS)

//
// Constants for some of the above EFI variables which typically have a value of
// UINT8 type.
//

#define DASHARO_FAN_CURVE_OPTION_SILENT        0
#define DASHARO_FAN_CURVE_OPTION_PERFORMANCE   1
#define DASHARO_FAN_CURVE_OPTION_OFF           2
#define DASHARO_FAN_CURVE_OPTION_CUSTOM        3

// Capacity of DASHARO_CUSTOM_FAN_CURVE. Raise to allow longer curves
#define DASHARO_FAN_CURVE_MAX_POINTS           4
#define DASHARO_FAN_CURVE_MAX_FANS             2

#define DASHARO_BATTERY_PROFILE_STANDARD       0
#define DASHARO_BATTERY_PROFILE_LONGEVITY      1
#define DASHARO_BATTERY_PROFILE_CUSTOM         2

//
// Charge thresholds (in percent) applied by the battery profiles.
//
#define DASHARO_BATTERY_STANDARD_START_THRESHOLD   95
#define DASHARO_BATTERY_STANDARD_STOP_THRESHOLD    98
#define DASHARO_BATTERY_LONGEVITY_START_THRESHOLD  78
#define DASHARO_BATTERY_LONGEVITY_STOP_THRESHOLD   80

#define DASHARO_ME_MODE_ENABLE                 0
#define DASHARO_ME_MODE_DISABLE_HECI           1
#define DASHARO_ME_MODE_DISABLE_HAP            2

#define DASHARO_OPTION_ROM_POLICY_DISABLE_ALL  0
#define DASHARO_OPTION_ROM_POLICY_ENABLE_ALL   1
#define DASHARO_OPTION_ROM_POLICY_VGA_ONLY     2

#define DASHARO_PCIE_BIFURCATION_1X4           0
#define DASHARO_PCIE_BIFURCATION_2X2           1
#define DASHARO_PCIE_BIFURCATION_4X1           2

#define DASHARO_SLEEP_TYPE_S0IX                0
#define DASHARO_SLEEP_TYPE_S3                  1

#define DASHARO_POWER_FAILURE_STATE_OFF        0
#define DASHARO_POWER_FAILURE_STATE_ON         1
#define DASHARO_POWER_FAILURE_STATE_KEEP       2
#define DASHARO_POWER_FAILURE_STATE_HIDDEN     0xff

#define DASHARO_USB_POWER_ON_WHEN_POWERED      0
#define DASHARO_USB_POWER_ALWAYS_ON            1

#define DASHARO_DGPU_DISABLED                  0
#define DASHARO_DGPU_ENABLED                   1
#define DASHARO_DGPU_ONLY                      2

// The values aren't random, they match FSP_M_CONFIG::SpdProfileSelected
#define DASHARO_MEMORY_PROFILE_JEDEC           0
#define DASHARO_MEMORY_PROFILE_XMP1            2
#define DASHARO_MEMORY_PROFILE_XMP2            3
#define DASHARO_MEMORY_PROFILE_XMP3            4

#define DASHARO_CPU_CORES_ENABLE_ALL           0xff
//
// Structures describing format of some of the above EFI variables.  Must be
// packed.
//

#pragma pack(push,1)

typedef struct {
  BOOLEAN  WatchdogEnable;
  UINT16   WatchdogTimeout;
} DASHARO_WATCHDOG_CONFIG;

typedef struct {
  BOOLEAN  IommuEnable;
  BOOLEAN  IommuHandoff;
} DASHARO_IOMMU_CONFIG;

typedef struct {
  UINT8  StartThreshold;
  UINT8  StopThreshold;
} DASHARO_BATTERY_CONFIG;

typedef struct {
  UINT8  Temp;  // degrees C
  UINT8  Duty;  // percent
} DASHARO_FAN_POINT;

typedef struct {
  UINT8              PointCount;
  DASHARO_FAN_POINT  Points[DASHARO_FAN_CURVE_MAX_POINTS];
} DASHARO_CUSTOM_FAN_CURVE;

typedef struct {
  DASHARO_CUSTOM_FAN_CURVE  Fans[DASHARO_FAN_CURVE_MAX_FANS];
} DASHARO_CUSTOM_FAN_CURVES;

#pragma pack(pop)

// Set of possible values of Dasharo variables.
typedef union {
  BOOLEAN  Boolean;
  UINT8    Uint8;

  DASHARO_WATCHDOG_CONFIG  Watchdog;
  DASHARO_IOMMU_CONFIG     Iommu;
  DASHARO_BATTERY_CONFIG   Battery;
  DASHARO_CUSTOM_FAN_CURVES FanCurves;
} DASHARO_VAR_DATA;

#endif
