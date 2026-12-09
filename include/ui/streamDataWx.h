#pragma once

#include "media/stream.h"
#include "ui/customWx.h"

#include <cstddef>
#include <optional>
#include <string>
#include <utility>

#include <wx/intl.h>
#include <wx/treectrl.h>

namespace videam::ui {

    inline wxString mediaTypeLabel(media::MediaType type)
    {
        switch (type) {
            case media::MediaType::Video: return _("Video");
            case media::MediaType::Audio: return _("Audio");
            case media::MediaType::Subtitle: return _("Subtitles");
            default: return _("Other");
        }
    }

    enum class SourceItemDataType {
        MediaFile,
        Stream,
        StreamMetadata
    };

    struct SourceTreeItemData final : wxTreeItemData {
        SourceTreeItemData(SourceItemDataType type, std::string mediaFile) :
            type(type), mediaFile(std::move(mediaFile))
        {}

        SourceTreeItemData(SourceItemDataType type, long streamIndex) :
            type(type), streamIndex(streamIndex)
        {}

        explicit SourceTreeItemData(SourceItemDataType type) :
            type(type)
        {}

        SourceItemDataType type;
        std::string mediaFile;
        long streamIndex = -1;
    };

    enum class OutputTableItemDataMetadata {
        Codec,
        Details,
        Language,
        Title,
        Default
    };

    struct OutputTableItemData {
        std::optional<OutputTableItemDataMetadata> metadataType;
        std::size_t index;
    };

    using OutputTable = ListTable<OutputTableItemData>;

}
