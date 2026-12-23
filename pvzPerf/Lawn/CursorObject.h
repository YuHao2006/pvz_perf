#pragma once
#include "misc/SimulationTime.h"
#include "GameObject.h"

class Reanimation;

class CursorObject : public GameObject
{
public:
	int						mSeedBankIndex;			//+0x24
	SeedType				mType;					//+0x28
	SeedType				mImitaterType;			//+0x2C
	CursorType				mCursorType;			//+0x30
	PickupID					mPickupID;				//+0x34
	PlantID					mGlovePlantID;			//+0x38
	PlantID					mDuplicatorPlantID;		//+0x3C
	PlantID					mCobCannonPlantID;		//+0x40
	Sexy::Deadline						mHammerEnd;		//+0x44
	ReanimationID			mReanimCursorID = REANIMATIONID_NULL;		//+0x48

public:
	CursorObject();
    Reanimation& EnsureHammerAnimation();

	void					Update();
    void Update(int x, int y); // Board-local pointer coordinates; also used by touch.
	void					Draw(Graphics* g);
    void Draw(Graphics* g, int x, int y);
	void					Die();
};

class CursorPreview : public GameObject
{
public:
	int						mGridX;
	int						mGridY;

public:
	CursorPreview();

	void					Update();
    void Update(int x, int y); // Board-local pointer coordinates.
	void					Draw(Graphics* g);
};

