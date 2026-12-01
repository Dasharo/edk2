/*++
Copyright (c)  1999  - 2014, Intel Corporation. All rights reserved

  SPDX-License-Identifier: BSD-2-Clause-Patent

--*/

/** @file
**/

#include <Library/PcdLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/UefiLib.h>
#include "BootPolicies.h"
#include <DasharoOptions.h>

#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>

NETWORK_BOOT_POLICY_PROTOCOL  mNetworkBootPolicy;
USB_STACK_POLICY_PROTOCOL mUsbStackPolicy;
USB_MASS_STORAGE_POLICY_PROTOCOL mUsbMassStoragePolicy;
PS2_CONTROLLER_POLICY_PROTOCOL mPs2ControllerPolicy;
SERIAL_REDIRECTION_POLICY_PROTOCOL mSerialRedirectionPolicy;

STATIC
BOOLEAN
IsSerialPortEnabled (
  IN CHAR16  *VarName
  )
{
  EFI_STATUS  Status;
  BOOLEAN     Enabled;
  UINTN       VarSize;

  //
  // Ports are enabled unless the toggle is supported and the user turned the
  // port off. A disabled port is not visible to the firmware, so there is
  // nothing to redirect the console to.
  //
  if (!FixedPcdGetBool (PcdSerialPortToggleEnabled)) {
    return TRUE;
  }

  VarSize = sizeof (Enabled);
  Status = gRT->GetVariable (
             VarName,
             &gDasharoSystemFeaturesGuid,
             NULL,
             &VarSize,
             &Enabled
             );
  if (EFI_ERROR (Status) || VarSize != sizeof (Enabled)) {
    return TRUE;
  }

  return Enabled;
}
FAST_BOOT_POLICY_PROTOCOL mFastBootPolicy;

/**
  Entry point for the Boot Policies Driver.
  @param ImageHandle       Image handle of this driver.
  @param SystemTable       Global system service table.
  @retval EFI_SUCCESS      Initialization complete.
**/
EFI_STATUS
EFIAPI
InitializeBootPolicies (
  IN EFI_HANDLE       ImageHandle,
  IN EFI_SYSTEM_TABLE *SystemTable
  )

{
  EFI_STATUS  Status = EFI_SUCCESS;
  BOOLEAN *EfiVar;
  UINTN VarSize = sizeof(BOOLEAN);
  UINT32 VarAttributes;
  BOOLEAN FUMEnabled;

  gBS = SystemTable->BootServices;
  gRT = SystemTable->RuntimeServices;

  mNetworkBootPolicy.Revision			= NETWORK_BOOT_POLICY_PROTOCOL_REVISION_01;
  mNetworkBootPolicy.NetworkBootEnabled		= FALSE; // disable by default
  mUsbStackPolicy.Revision			= USB_STACK_POLICY_PROTOCOL_REVISION_01;
  mUsbStackPolicy.UsbStackEnabled		= TRUE;
  mUsbMassStoragePolicy.Revision		= USB_MASS_STORAGE_POLICY_PROTOCOL_REVISION_01;
  mUsbMassStoragePolicy.UsbMassStorageEnabled	= TRUE;
  mPs2ControllerPolicy.Revision			= PS2_CONTROLLER_POLICY_PROTOCOL_REVISION_01;
  mPs2ControllerPolicy.Ps2ControllerEnabled	= TRUE;
  mSerialRedirectionPolicy.Revision = SERIAL_REDIRECTION_POLICY_PROTOCOL_REVISION_01;
  mSerialRedirectionPolicy.SerialRedirectionEnabled = FALSE;
  mFastBootPolicy.Revision = FAST_BOOT_POLICY_PROTOCOL_REVISION_01;
  mFastBootPolicy.FastBootEnabled = FALSE;

  Status = GetVariable2 (
             DASHARO_VAR_NETWORK_BOOT,
             &gDasharoSystemFeaturesGuid,
             (VOID **) &EfiVar,
             &VarSize
             );


  if (Status == EFI_NOT_FOUND)
    mNetworkBootPolicy.NetworkBootEnabled = FixedPcdGetBool(PcdDefaultNetworkBootEnable);
  else if ((Status != EFI_NOT_FOUND) && (VarSize == sizeof(*EfiVar)))
    mNetworkBootPolicy.NetworkBootEnabled = *EfiVar;

  if (mNetworkBootPolicy.NetworkBootEnabled) {
    gBS->InstallMultipleProtocolInterfaces (
      &ImageHandle,
      &gDasharoNetworkBootPolicyGuid,
      &mNetworkBootPolicy,
      NULL
      );
    DEBUG ((EFI_D_INFO, "Boot Policy: Enabling network stack\n"));
  }

  // A hidden option can't be turned back on, so ignore a stale variable
  if (FixedPcdGetBool(PcdUsbMenuShowUsbStackOption)) {
    Status = GetVariable2 (
               DASHARO_VAR_USB_STACK,
               &gDasharoSystemFeaturesGuid,
               (VOID **) &EfiVar,
               &VarSize
               );

    if ((Status == EFI_SUCCESS) && (VarSize == sizeof(*EfiVar)))
      mUsbStackPolicy.UsbStackEnabled = *EfiVar;
  }

  if (mUsbStackPolicy.UsbStackEnabled) {
    gBS->InstallMultipleProtocolInterfaces (
      &ImageHandle,
      &gDasharoUsbDriverPolicyGuid,
      &mUsbStackPolicy,
      NULL
      );
    DEBUG ((EFI_D_INFO, "Boot Policy: Enabling USB stack\n"));
  } else {
    DEBUG ((EFI_D_INFO, "Boot Policy: Not enabling USB stack\n"));
  }

  Status = GetVariable2 (
             DASHARO_VAR_USB_MASS_STORAGE,
             &gDasharoSystemFeaturesGuid,
             (VOID **) &EfiVar,
             &VarSize
             );

  if ((Status == EFI_SUCCESS) && (VarSize == sizeof(*EfiVar)))
    mUsbMassStoragePolicy.UsbMassStorageEnabled = *EfiVar;
  else
    mUsbMassStoragePolicy.UsbMassStorageEnabled = TRUE; // enable USB boot by default

  if (mUsbMassStoragePolicy.UsbMassStorageEnabled && mUsbStackPolicy.UsbStackEnabled) {
    gBS->InstallMultipleProtocolInterfaces (
      &ImageHandle,
      &gDasharoUsbMassStoragePolicyGuid,
      &mUsbMassStoragePolicy,
      NULL
      );
    DEBUG ((EFI_D_INFO, "Boot Policy: Enabling USB Mass Storage\n"));
  } else {
    DEBUG ((EFI_D_INFO, "Boot Policy: Not enabling USB Mass Storage\n"));
  }

  Status = GetVariable2 (
             DASHARO_VAR_PS2_CONTROLLER,
             &gDasharoSystemFeaturesGuid,
             (VOID **) &EfiVar,
             &VarSize
             );

  if ((Status != EFI_NOT_FOUND) && (VarSize == sizeof(*EfiVar)))
    mPs2ControllerPolicy.Ps2ControllerEnabled = *EfiVar;
  else
    mPs2ControllerPolicy.Ps2ControllerEnabled = TRUE; // enable PS2 by default

  if (mPs2ControllerPolicy.Ps2ControllerEnabled) {
    gBS->InstallMultipleProtocolInterfaces (
      &ImageHandle,
      &gDasharoPs2ControllerPolicyGuid,
      &mPs2ControllerPolicy,
      NULL
      );
    DEBUG ((EFI_D_INFO, "Boot Policy: Enabling PS2 Controller\n"));
  }

  VarSize = sizeof(BOOLEAN);
  Status = GetVariable2 (
             DASHARO_VAR_SERIAL_REDIRECTION,
             &gDasharoSystemFeaturesGuid,
             (VOID **) &EfiVar,
             &VarSize
             );


  if (EFI_ERROR (Status))
    mSerialRedirectionPolicy.SerialRedirectionEnabled = FixedPcdGetBool(PcdSerialRedirectionDefaultState);
  else if (!EFI_ERROR (Status) && (VarSize == sizeof(*EfiVar)))
    mSerialRedirectionPolicy.SerialRedirectionEnabled = *EfiVar;

  /* Console can't be redirected to a disabled port */
  if (!IsSerialPortEnabled (DASHARO_VAR_SERIAL_PORT_ENABLE))
    mSerialRedirectionPolicy.SerialRedirectionEnabled = FALSE;

  /* Check if second port redirection is enabled */
  if (FixedPcdGetBool (PcdHave2ndUart) &&
      IsSerialPortEnabled (DASHARO_VAR_SERIAL_PORT2_ENABLE)) {
    VarSize = sizeof(BOOLEAN);
    Status = GetVariable2 (
               DASHARO_VAR_SERIAL_REDIRECTION2,
               &gDasharoSystemFeaturesGuid,
               (VOID **) &EfiVar,
               &VarSize
               );

    if (EFI_ERROR (Status))
      mSerialRedirectionPolicy.SerialRedirectionEnabled |= FixedPcdGetBool(PcdSerialRedirection2DefaultState);
    else if (!EFI_ERROR (Status) && (VarSize == sizeof(*EfiVar)))
      mSerialRedirectionPolicy.SerialRedirectionEnabled |= *EfiVar;
  }

  if (mSerialRedirectionPolicy.SerialRedirectionEnabled) {
    gBS->InstallMultipleProtocolInterfaces (
      &ImageHandle,
      &gDasharoSerialRedirectionPolicyGuid,
      &mSerialRedirectionPolicy,
      NULL
      );
    DEBUG ((EFI_D_INFO, "Boot Policy: Enabling Serial Redirection\n"));
  }

  VarSize = sizeof (FUMEnabled);

  Status = GetVariable3 (
      DASHARO_VAR_FIRMWARE_UPDATE_MODE_ACTIVE,
      &gDasharoSystemFeaturesGuid,
      (VOID **) &EfiVar,
      &VarSize,
      &VarAttributes
      );

  // Ignore the variable if it wasn't created by the firmware
  if (EFI_ERROR(Status) || VarSize != sizeof(FUMEnabled) ||
      VarAttributes != DASHARO_FUM_ACTIVE_ATTRIBUTES) {
    FUMEnabled = FALSE;
  } else {
    FUMEnabled = *EfiVar;
  }

  if (FixedPcdGetBool (PcdFastBootFeatureEnabled)) {

    VarSize = sizeof(BOOLEAN);
    Status = GetVariable2(
                    DASHARO_VAR_FAST_BOOT,
                    &gDasharoSystemFeaturesGuid,
                    (VOID **) &EfiVar,
                    &VarSize
                    );
    if (EFI_ERROR (Status))
      mFastBootPolicy.FastBootEnabled = FALSE;
    else if (!EFI_ERROR (Status) && (VarSize == sizeof(*EfiVar)))
      mFastBootPolicy.FastBootEnabled = *EfiVar;

    if (mFastBootPolicy.FastBootEnabled && !FUMEnabled) {
      PcdSetBoolS(PcdConInConnectOnDemand, TRUE);

      gBS->InstallMultipleProtocolInterfaces (
        &ImageHandle,
        &gDasharoFastBootPolicyGuid,
        &mFastBootPolicy,
        NULL
        );
      DEBUG ((EFI_D_INFO, "Boot Policy: Enabling Fast Boot\n"));
    }
  }

  return EFI_SUCCESS;
}
