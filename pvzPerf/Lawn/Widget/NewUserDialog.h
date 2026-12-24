#pragma once
#include "Lawn/LawnCommon.h"
#include "LawnDialog.h"
#include "widget/EditListener.h"

class NewUserDialog : public LawnDialog, public EditListener
{
public:
	EditWidget*			mNameEditWidget;		//+0x174

public:
	NewUserDialog(bool isRename);
	virtual ~NewUserDialog();

	virtual int			GetPreferredHeight(int theWidth);
	virtual void		Resize(int theX, int theY, int theWidth, int theHeight);
	virtual void		AddedToManager(WidgetManager* theWidgetManager);
	virtual void		RemovedFromManager(WidgetManager* theWidgetManager);
	virtual void		Draw(Graphics* g);
	virtual void		EditWidgetText(int theId, const SexyString& theString);
	virtual bool		AllowChar(int, SexyChar theChar);
	SexyString			GetName();
	void				SetName(const SexyString& theName);
};

