#include "Hud.h"
#include "XBitmap.h"

namespace NXSys2DApp
{
	namespace
	{
		const NXBasics::CBitmap* hudBitmap = nullptr;
		const NXBasics::CBitmap* scratchBitmap = nullptr;
	}

	void SetSoftwareHudBitmaps(const NXBasics::CBitmap* hud, const NXBasics::CBitmap* scratch)
	{
		hudBitmap = hud;
		scratchBitmap = scratch;
	}

	bool IsRemasterHudBitmap(const NXBasics::CBitmap* bitmap)
	{
		if (!hudBitmap || !bitmap)
			return false;

		while (bitmap->GetSourceBitmap())
			bitmap = bitmap->GetSourceBitmap();

		return bitmap == hudBitmap || bitmap == scratchBitmap;
	}
}
