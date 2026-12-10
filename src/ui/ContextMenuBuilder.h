#pragma once

#include <QMenu>
#include <QString>
#include <memory>

namespace Jonaki {

class MainWindow;

/**
 * @brief Builds and populates the clean-room PotPlayer context menu tree
 * matching the implemented playback, audio, video, subtitle, and playlist actions.
 */
class ContextMenuBuilder {
public:
    static std::unique_ptr<QMenu> buildMenu(MainWindow* parentWindow);
};

} // namespace Jonaki
