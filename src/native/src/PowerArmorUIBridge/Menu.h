#pragma once
#include <string>
#include "VoicePolicy.h"
namespace Aozora::PA::UI {
void UpgradeVoiceSettings();
std::string LocalizeHUDMessage(const std::string& message);
void PlayVoice(Voice event);
void PlayDeployStart();
void ShowDeployPulse();
void RegisterMenu();
void QueueToggle();
void QueueInventoryLauncher(bool primary);
bool NativeDeploymentEnabled();
bool DeploymentSpaceCheck();
void QueueTranslations();
bool DirectPrimaryReadsEnabled();
void ServiceInventoryLaunchers();
void QueueClose();
void QueueRefresh();
void QueueMarkerRefresh();
int KeyboardLookDirection();
}
