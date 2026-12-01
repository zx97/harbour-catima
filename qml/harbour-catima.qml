/*
 * harbour-catima — native Sailfish OS loyalty card wallet.
 *
 * Copyright (C) 2026
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
import QtQuick 2.0
import Sailfish.Silica 1.0
import "pages"
import "cover"

ApplicationWindow {
    id: app
    visible: true

    initialPage: Component {
        CardListPage { }
    }

    cover: Component {
        CoverPage { }
    }
}
