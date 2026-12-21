#include "platform/FileDialog.hpp"

#include <vector>

#include "core/Log.hpp"

#if !defined(__EMSCRIPTEN__)
#include <nfd.hpp>
#endif // !__EMSCRIPTEN__

namespace platform
{

void FileDialog::open(
	std::span<const FileFilter> filters, FileCallback callback)
{
#if defined(__EMSCRIPTEN__)
	// TODO: <input type="file">, like Tracy's TracyFileselector.cpp.
#else  // !__EMSCRIPTEN__
	NFD::Guard guard;

	// NFD's filter items point into our strings, which outlive the call.
	std::vector<nfdu8filteritem_t> items;
	items.reserve(filters.size());
	for (const FileFilter& filter : filters)
	{
		items.push_back({filter.name.c_str(), filter.extensions.c_str()});
	}

	NFD::UniquePathU8 path;
	const nfdresult_t result = NFD::OpenDialog(
		path, items.data(), static_cast<nfdfiltersize_t>(items.size()));

	if (result == NFD_OKAY)
	{
		callback(std::filesystem::path{
			std::u8string_view{
				reinterpret_cast<const char8_t*>(path.get()),
			},
		});
	}
	else if (result == NFD_ERROR)
	{
		OP_LOG_ERROR("FileDialog::open: {}", NFD_GetError());
	}
	// NFD_CANCEL: the user closed the dialog, so nothing to do.
#endif // __EMSCRIPTEN__
}

} // namespace platform
