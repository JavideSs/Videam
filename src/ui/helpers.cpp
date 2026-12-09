#include "ui/main.h"

#include <wx/filefn.h>
#include <wx/intl.h>
#include <wx/log.h>
#include <wx/msgdlg.h>
#include <wx/utils.h>

namespace videam::ui {

    bool MainFrame::CanCompose() const
    {
        return composition_.hasVideo();
    }

    bool MainFrame::ValidateForCompose()
    {
        if (compositionState_.isRunning)
            return false;

        if (!CanCompose()) {
            wxMessageBox(
                _("Add at least one video track to the composition."),
                _("Could not compose"),
                wxOK | wxICON_INFORMATION,
                this
            );
            return false;
        }

        return true;
    }

    bool MainFrame::ClosePreview()
    {
        const wxString previewPath = ui::toWxString(CompositionState::PreviewOutputPath());
        if (wxFileExists(previewPath)) {
            wxLogNull suppressRemoveError;
            if (!wxRemoveFile(previewPath)) {
                wxMessageBox(
                    _("Close the player that is using the current preview."),
                    _("Preview in use"),
                    wxOK | wxICON_INFORMATION,
                    this
                );
                return false;
            }
        }
        return true;
    }

    bool MainFrame::CanProceedUnlessComposing()
    {
        if (compositionState_.isRunning) {
            wxMessageBox(
                _("Wait for the composition to finish."),
                _("Composition in progress"),
                wxOK | wxICON_INFORMATION,
                this
            );
            return false;
        }
        return true;
    }

    bool MainFrame::PrepareForClose()
    {
        return CanProceedUnlessComposing() && ClosePreview();
    }

    bool MainFrame::OpenWithDefaultApplication(const wxString& path, const wxString& itemType)
    {
        if (wxLaunchDefaultApplication(path))
            return true;

        wxMessageBox(
            WxFormat(_("Could not open %s."), itemType),
            _("Could not open"),
            wxOK | wxICON_ERROR,
            this
        );
        return false;
    }

}
