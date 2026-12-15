#include "Combat/CombatFeedbackDataAsset.h"
#include "Engine/DataTable.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Ashbound.h"

namespace AshboundData
{
	UDataTable* LoadCsvTable(UObject* Outer, UScriptStruct* RowStruct, const FString& RelativeDataPath)
	{
		if (!RowStruct)
		{
			return nullptr;
		}

		const FString FullPath = FPaths::Combine(FPaths::ProjectDir(), TEXT("Data"), RelativeDataPath);
		FString CsvContent;
		if (!FFileHelper::LoadFileToString(CsvContent, *FullPath))
		{
			UE_LOG(LogAshbound, Warning, TEXT("Failed to read CSV table at %s"), *FullPath);
			return nullptr;
		}

		UDataTable* Table = NewObject<UDataTable>(Outer ? Outer : GetTransientPackage());
		Table->RowStruct = RowStruct;
		const TArray<FString> Problems = Table->CreateTableFromCSVString(CsvContent);
		for (const FString& Problem : Problems)
		{
			UE_LOG(LogAshbound, Warning, TEXT("CSV import warning (%s): %s"), *RelativeDataPath, *Problem);
		}
		return Table;
	}
}
