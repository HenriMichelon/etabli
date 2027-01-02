# GNU LGPL v3 with AI Restrictions
# Copyright (c) 2026-present, Henri Michelon
#
# This software is licensed under the GNU Lesser General Public
# License version 3 (LGPL v3), with additional restrictions
# prohibiting its use for training or improving artificial
# intelligence and machine learning systems.
#
# Commercial use, modification, and redistribution are permitted,
# subject to the terms and conditions of the license.
#
# This software is provided "AS IS", without warranty of any kind.
#
# See the LICENSE file at the root of this repository for
# the complete license terms and conditions.

[CmdletBinding(SupportsShouldProcess)]
param(
    [Parameter(Mandatory)]
    [ValidateSet('Etabli', 'Explorer')]
    [string] $Shell,

    [string] $EtabliPath,

    [ValidatePattern('^S-1-5-21-(\d+-){3}\d+$')]
    [string] $RecoveryUserSid
)

$ErrorActionPreference = 'Stop'
$shellKey = 'Software\Microsoft\Windows\CurrentVersion\Policies\System'
$backupName = 'EtabliPreviousShell'
$managedName = 'EtabliManagedShell'

if ($RecoveryUserSid -and $Shell -ne 'Explorer') {
    throw '-RecoveryUserSid is only available when restoring Explorer.'
}
if ($Shell -eq 'Etabli') {
    if (-not $EtabliPath) {
        throw 'Specify the installed executable with -EtabliPath.'
    }
    $executable = Get-Item -LiteralPath $EtabliPath
    if ($executable -isnot [System.IO.FileInfo] -or $executable.Extension -ne '.exe') {
        throw '-EtabliPath must point to an existing .exe file.'
    }
    $command = '"{0}" --desktop-session' -f $executable.FullName
} elseif ($EtabliPath) {
    throw '-EtabliPath is only available when selecting Etabli.'
}

$target = if ($RecoveryUserSid) { $RecoveryUserSid } else { 'current Windows user' }
if (-not $PSCmdlet.ShouldProcess($target, "Set login shell to $Shell")) {
    return
}

$mount = $null
$loadedHive = $null
$settings = $null
try {
    $hive = [Microsoft.Win32.Registry]::CurrentUser
    if ($RecoveryUserSid) {
        $identity = [Security.Principal.WindowsIdentity]::GetCurrent()
        $principal = [Security.Principal.WindowsPrincipal]::new($identity)
        if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
            throw 'Open PowerShell as administrator to recover another profile.'
        }
        $loadedHive = [Microsoft.Win32.Registry]::Users.OpenSubKey($RecoveryUserSid, $true)
        if (-not $loadedHive) {
            $profileKey = "HKLM:\SOFTWARE\Microsoft\Windows NT\CurrentVersion\ProfileList\$RecoveryUserSid"
            $profilePath = Get-ItemPropertyValue -LiteralPath $profileKey -Name ProfileImagePath
            $hivePath = Join-Path ([Environment]::ExpandEnvironmentVariables($profilePath)) 'NTUSER.DAT'
            $mountName = 'EtabliRecovery_' + [Guid]::NewGuid().ToString('N')
            & reg.exe load "HKU\$mountName" $hivePath
            if ($LASTEXITCODE -ne 0) {
                throw 'Could not load the profile hive.'
            }
            $mount = $mountName
            $loadedHive = [Microsoft.Win32.Registry]::Users.OpenSubKey($mount, $true)
            if (-not $loadedHive) {
                throw 'Could not open the loaded profile hive.'
            }
        }
        $hive = $loadedHive
    }

    if ($Shell -eq 'Etabli') {
        $settings = $hive.CreateSubKey($shellKey)
    } else {
        $settings = $hive.OpenSubKey($shellKey, $true)
    }
    if (-not $settings) {
        return
    }

    $current = $settings.GetValue('Shell', $null)
    $managed = $settings.GetValue($managedName, $null)
    $previous = $settings.GetValue($backupName, $null)
    if ($Shell -eq 'Etabli') {
        if ($current -eq $command -and $managed -eq $command) {
            return
        }
        if ($null -ne $current -and
            ($settings.GetValueKind('Shell') -ne [Microsoft.Win32.RegistryValueKind]::String -or
                $current -ne 'explorer.exe')) {
            throw 'Restore Explorer before installing Etabli over an existing custom shell.'
        }
        if ($null -eq $current) {
            $settings.DeleteValue($backupName, $false)
        } else {
            $settings.SetValue($backupName, $current, [Microsoft.Win32.RegistryValueKind]::String)
        }
        $settings.SetValue($managedName, $command, [Microsoft.Win32.RegistryValueKind]::String)
        $settings.SetValue('Shell', $command, [Microsoft.Win32.RegistryValueKind]::String)
    } else {
        if ($null -eq $managed -or $current -ne $managed) {
            if ($null -ne $current -and $current -ne 'explorer.exe') {
                throw 'The current shell was not installed by this script.'
            }
            return
        }
        if ($null -eq $previous) {
            $settings.DeleteValue('Shell')
        } else {
            $settings.SetValue('Shell', $previous, [Microsoft.Win32.RegistryValueKind]::String)
        }
        $settings.DeleteValue($managedName)
        $settings.DeleteValue($backupName, $false)
    }
    Write-Output 'The change takes effect at the next sign-in.'
} finally {
    if ($settings) {
        $settings.Dispose()
    }
    if ($loadedHive) {
        $loadedHive.Dispose()
    }
    if ($mount) {
        & reg.exe unload "HKU\$mount"
        if ($LASTEXITCODE -ne 0) {
            throw "Could not unload HKU\$mount."
        }
    }
}
