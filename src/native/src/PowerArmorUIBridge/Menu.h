#pragma once
#include <string>
namespace Aozora::PA::UI {
enum class Voice { Open, Close, Store, Deploy, SummonPrimary, RecallPrimary };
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
