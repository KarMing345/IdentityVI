#pragma once

#include "CoreMinimal.h"

/** 房主能选的地图。加新地图时，这里、DefaultGame.ini 的 MapsToCook 和 Tools/Art/plans.py 都要加。 */
namespace IVMaps
{
	struct FMapInfo
	{
		const TCHAR* Name;
		const TCHAR* Detail;
		const TCHAR* Path;
		/** /Game/IVI/UI/T_<Picture>，从正上方拍的场景。 */
		const TCHAR* Picture;
	};

	inline constexpr FMapInfo All[] = {
		{ TEXT("Classic Library"), TEXT("The original map. Reading rooms joined by doors and windows."), TEXT("/Game/IVI/Maps/L_Library"), TEXT("MapClassic") },
		{ TEXT("Grand Hall"), TEXT("One big hall in the middle. Easy to learn."), TEXT("/Game/IVI/Maps/L_Library_A"), TEXT("MapA") },
		{ TEXT("Book Street"), TEXT("Alleys between blocks of books. Something at every corner."), TEXT("/Game/IVI/Maps/L_Library_B"), TEXT("MapB") },
		{ TEXT("Long Corridor"), TEXT("Rooms along one corridor. Many windows to climb."), TEXT("/Game/IVI/Maps/L_Library_C"), TEXT("MapC") },
		{ TEXT("Nine Rooms"), TEXT("Three rows of three rooms, each one different."), TEXT("/Game/IVI/Maps/L_Library_D"), TEXT("MapD") },
	};
	inline constexpr int32 Num = UE_ARRAY_COUNT(All);
	inline constexpr int32 Default = 0;
	/** 地图网址上的选项名：大厅 → 对局 → 大厅，选过的地图不会丢。 */
	inline constexpr const TCHAR* Option = TEXT("Map");
}
