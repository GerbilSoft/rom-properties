/***************************************************************************
 * ROM Properties Page shell extension. (gtk/tests)                        *
 * SortFuncsTest_gtk4.cpp: sort_funcs.c test (GTK4)                        *
 *                                                                         *
 * Copyright (c) 2016-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

// Google Test
#include "gtest_init.hpp"

// GTK
#include <gtk/gtk.h>

// sort_funcs.h
#include "ListDataItem.h"
#include "gtk4/sort_funcs.h"

// for ARRAY_SIZE()
#include "common.h"

// C includes (C++ namespace)
#include <cstdio>

// C++ STL classes
using std::array;
using std::string;

// libfmt
#include "rp-libfmt.h"

// Test data
#include "SortFuncsTest_data.h"

namespace RomPropertiesGTK { namespace Tests {

class SortFuncsTest_gtk4 : public ::testing::Test
{
protected:
	SortFuncsTest_gtk4()
		: listStore(nullptr)
		, sortProxy(nullptr)
	{}

	~SortFuncsTest_gtk4() override
	{
		// GtkSortListModel takes ownership of listStore,
		// so listStore will get unref()'d when sortProxy does.
		g_clear_object(&sortProxy);
	}

public:
	void TearDown() override;

protected:
	GListStore *listStore;		// List data
	GtkSortListModel *sortProxy;	// Sort proxy

public:
	/**
	 * Set up the listStore and sortProxy using list_data_randomized.
	 */
	void setUpListStore_list_data_randomized(void);

	/**
	 * Set up the listStore and sortProxy using a short list of numbers with string prefixes.
	 */
	void setUpListStore_prefixed_numbers(void);

	// Sorting order (function pointers) [ascending order]
	static constexpr array<GCompareDataFunc, 4> sort_funcs_asc = {{
		// Column 0: Greek alphabet, standard sort
		rp_sort_RFT_LISTDATA_standard,
		// Column 1: Greek alphabet, case-insensitive sort
		rp_sort_RFT_LISTDATA_nocase,
		// Column 2: Numbers, standard sort
		rp_sort_RFT_LISTDATA_standard,
		// Column 3: Numbers, numeric sort
		rp_sort_RFT_LISTDATA_numeric,
	}};

	static gint rp_sort_RFT_LISTDATA_standard_DESC(gconstpointer a, gconstpointer b, gpointer userdata);
	static gint rp_sort_RFT_LISTDATA_nocase_DESC(gconstpointer a, gconstpointer b, gpointer userdata);
	static gint rp_sort_RFT_LISTDATA_numeric_DESC(gconstpointer a, gconstpointer b, gpointer userdata);

	// Sorting order (function pointers) [descending order]
	static constexpr array<GCompareDataFunc, 4> sort_funcs_desc = {{
		// Column 0: Greek alphabet, standard sort
		rp_sort_RFT_LISTDATA_standard_DESC,
		// Column 1: Greek alphabet, case-insensitive sort
		rp_sort_RFT_LISTDATA_nocase_DESC,
		// Column 2: Numbers, standard sort
		rp_sort_RFT_LISTDATA_standard_DESC,
		// Column 3: Numbers, numeric sort
		rp_sort_RFT_LISTDATA_numeric_DESC,
	}};
};

gint SortFuncsTest_gtk4::rp_sort_RFT_LISTDATA_standard_DESC(gconstpointer a, gconstpointer b, gpointer userdata)
{
	return -rp_sort_RFT_LISTDATA_standard(a, b, userdata);
}

gint SortFuncsTest_gtk4::rp_sort_RFT_LISTDATA_nocase_DESC(gconstpointer a, gconstpointer b, gpointer userdata)
{
	return -rp_sort_RFT_LISTDATA_nocase(a, b, userdata);
}

gint SortFuncsTest_gtk4::rp_sort_RFT_LISTDATA_numeric_DESC(gconstpointer a, gconstpointer b, gpointer userdata)
{
	return -rp_sort_RFT_LISTDATA_numeric(a, b, userdata);
}

void SortFuncsTest_gtk4::TearDown()
{
	// GtkSortListModel takes ownership of listStore,
	// so listStore will get unref()'d when sortProxy does.
	g_clear_object(&sortProxy);
}

/**
 * Set up the listStore and sortProxy using list_data_randomized.
 */
void SortFuncsTest_gtk4::setUpListStore_list_data_randomized(void)
{
	assert(listStore == nullptr);
	assert(sortProxy == nullptr);

	// Create the GListStore and sort proxy tree models.
	// ListDataItem will be used so we can effectively test sort_funcs.c.
	// NOTE: GtkSortListModel takes ownership of listStore,
	// so listStore will get unref()'d when sortProxy does.
	listStore = g_list_store_new(RP_TYPE_LIST_DATA_ITEM);
	sortProxy = gtk_sort_list_model_new(G_LIST_MODEL(listStore), nullptr);

	// Add the "randomized" list data.
	// NOTE: Outer vector is rows, not columns!
	// TODO: Add from the sorted data, then do a random sort?
	for (const auto *const p : list_data_randomized) {
		RpListDataItem *const item = rp_list_data_item_new(4, RP_LIST_DATA_ITEM_COL0_TYPE_TEXT);
		rp_list_data_item_set_column_text(item, 0, p[0]);
		rp_list_data_item_set_column_text(item, 1, p[1]);
		rp_list_data_item_set_column_text(item, 2, p[2]);
		rp_list_data_item_set_column_text(item, 3, p[3]);
		g_list_store_append(listStore, item);
		g_object_unref(item);
	}
}

/**
 * Set up the listStore and sortProxy using a short list of numbers with string prefixes.
 */
void SortFuncsTest_gtk4::setUpListStore_prefixed_numbers(void)
{
	assert(listStore == nullptr);
	assert(sortProxy == nullptr);

	// Create the GListStore and sort proxy tree models.
	// ListDataItem will be used so we can effectively test sort_funcs.c.
	// NOTE: GtkSortListModel takes ownership of listStore,
	// so listStore will get unref()'d when sortProxy does.
	listStore = g_list_store_new(RP_TYPE_LIST_DATA_ITEM);
	sortProxy = gtk_sort_list_model_new(G_LIST_MODEL(listStore), nullptr);

	// Add the "randomized" list data.
	// NOTE: Outer vector is rows, not columns!
	// TODO: Add from the sorted data, then do a random sort?
	for (const auto *const p : numeric_data_with_string_prefixes_randomized) {
		RpListDataItem *const item = rp_list_data_item_new(1, RP_LIST_DATA_ITEM_COL0_TYPE_TEXT);
		rp_list_data_item_set_column_text(item, 0, p);
		g_list_store_append(listStore, item);
		g_object_unref(item);
	}
}

/**
 * Test sorting each column in ascending order.
 */
TEST_F(SortFuncsTest_gtk4, ascendingSort)
{
	setUpListStore_list_data_randomized();

	static constexpr int columnCount = 4;
	const unsigned int rowCount = g_list_model_get_n_items(G_LIST_MODEL(listStore));
	ASSERT_GT(rowCount, 0U) << "No rows available???";
	ASSERT_EQ(rowCount, g_list_model_get_n_items(G_LIST_MODEL(sortProxy))) << "Sort proxy row count doesn't match the original model!";

	for (int col = 0; col < columnCount; col++) {
		GtkCustomSorter *const sorter = gtk_custom_sorter_new(sort_funcs_asc[col], GINT_TO_POINTER(col), nullptr);
		gtk_sort_list_model_set_sorter(GTK_SORT_LIST_MODEL(sortProxy), GTK_SORTER(sorter));

		unsigned int row;
		for (row = 0; row < rowCount; row++) {
			RpListDataItem *const item = RP_LIST_DATA_ITEM(g_list_model_get_item(G_LIST_MODEL(sortProxy), row));
			EXPECT_NE(item, nullptr) << "Unexpected NULL item received";
			if (!item) {
				continue;
			}

			// Get the string from this column.
			const char *str = rp_list_data_item_get_column_text(item, col);
			EXPECT_STREQ(sorted_strings_asc[col][row], str) << "sorting column " << col << ", checking row " << row;

			// NOTE: g_list_model_get_item() takes a reference on the item object.
			// Drop the reference here to prevent a memory leak.
			g_object_unref(item);
		};

		gtk_sort_list_model_set_sorter(GTK_SORT_LIST_MODEL(sortProxy), nullptr);
		g_object_unref(sorter);
		ASSERT_EQ(rowCount, row) << "Row count does not match the number of rows received";
	}
}

/**
 * Test sorting each column in descending order.
 */
TEST_F(SortFuncsTest_gtk4, descendingSort)
{
	setUpListStore_list_data_randomized();

	static constexpr int columnCount = 4;
	const unsigned int rowCount = g_list_model_get_n_items(G_LIST_MODEL(listStore));
	ASSERT_GT(rowCount, 0U) << "No rows available???";
	ASSERT_EQ(rowCount, g_list_model_get_n_items(G_LIST_MODEL(sortProxy))) << "Sort proxy row count doesn't match the original model!";

	for (int col = 0; col < columnCount; col++) {
		GtkCustomSorter *const sorter = gtk_custom_sorter_new(sort_funcs_desc[col], GINT_TO_POINTER(col), nullptr);
		gtk_sort_list_model_set_sorter(GTK_SORT_LIST_MODEL(sortProxy), GTK_SORTER(sorter));

		unsigned int row;
		for (row = 0; row < rowCount; row++) {
			RpListDataItem *const item = RP_LIST_DATA_ITEM(g_list_model_get_item(G_LIST_MODEL(sortProxy), row));
			EXPECT_NE(item, nullptr) << "Unexpected NULL item received";
			if (!item) {
				continue;
			}

			// Get the string from this column.
			const char *str = rp_list_data_item_get_column_text(item, col);
			const int drow = ARRAY_SIZE(sorted_strings_asc[row]) - row - 1;
			EXPECT_STREQ(sorted_strings_asc[col][drow], str) << "sorting column " << col << ", checking row " << row;

			// NOTE: g_list_model_get_item() takes a reference on the item object.
			// Drop the reference here to prevent a memory leak.
			g_object_unref(item);
		};

		gtk_sort_list_model_set_sorter(GTK_SORT_LIST_MODEL(sortProxy), nullptr);
		g_object_unref(sorter);
		ASSERT_EQ(rowCount, row) << "Row count does not match the number of rows received";
	}
}

/**
 * Test sorting numeric values with a string prefix, in ascending order.
 */
TEST_F(SortFuncsTest_gtk4, ascendingSort_numericWithStringPrefix)
{
	setUpListStore_prefixed_numbers();

	//static constexpr int columnCount = 1;
	const unsigned int rowCount = g_list_model_get_n_items(G_LIST_MODEL(listStore));
	ASSERT_GT(rowCount, 0U) << "No rows available???";
	ASSERT_EQ(rowCount, g_list_model_get_n_items(G_LIST_MODEL(sortProxy))) << "Sort proxy row count doesn't match the original model!";

	// Only one column here.
	GtkCustomSorter *const sorter = gtk_custom_sorter_new(rp_sort_RFT_LISTDATA_numeric, GINT_TO_POINTER(0), nullptr);
	gtk_sort_list_model_set_sorter(GTK_SORT_LIST_MODEL(sortProxy), GTK_SORTER(sorter));

	unsigned int row;
	for (row = 0; row < rowCount; row++) {
		RpListDataItem *const item = RP_LIST_DATA_ITEM(g_list_model_get_item(G_LIST_MODEL(sortProxy), row));
		EXPECT_NE(item, nullptr) << "Unexpected NULL item received";
		if (!item) {
			continue;
		}

		// Get the string from this column.
		const char *str = rp_list_data_item_get_column_text(item, 0);
		EXPECT_STREQ(numeric_data_with_string_prefixes_sorted_asc[row], str) << "checking row " << row;

		// NOTE: g_list_model_get_item() takes a reference on the item object.
		// Drop the reference here to prevent a memory leak.
		g_object_unref(item);
	};

	gtk_sort_list_model_set_sorter(GTK_SORT_LIST_MODEL(sortProxy), nullptr);
	g_object_unref(sorter);
	ASSERT_EQ(rowCount, row) << "Row count does not match the number of rows received";
}

/**
 * Test sorting numeric values with a string prefix, in descending order.
 */
TEST_F(SortFuncsTest_gtk4, descendingSort_numericWithStringPrefix)
{
	setUpListStore_prefixed_numbers();

	//static constexpr int columnCount = 1;
	const unsigned int rowCount = g_list_model_get_n_items(G_LIST_MODEL(listStore));
	ASSERT_GT(rowCount, 0U) << "No rows available???";
	ASSERT_EQ(rowCount, g_list_model_get_n_items(G_LIST_MODEL(sortProxy))) << "Sort proxy row count doesn't match the original model!";

	// Only one column here.
	GtkCustomSorter *const sorter = gtk_custom_sorter_new(rp_sort_RFT_LISTDATA_numeric_DESC, GINT_TO_POINTER(0), nullptr);
	gtk_sort_list_model_set_sorter(GTK_SORT_LIST_MODEL(sortProxy), GTK_SORTER(sorter));

	unsigned int row;
	for (row = 0; row < rowCount; row++) {
		RpListDataItem *const item = RP_LIST_DATA_ITEM(g_list_model_get_item(G_LIST_MODEL(sortProxy), row));
		EXPECT_NE(item, nullptr) << "Unexpected NULL item received";
		if (!item) {
			continue;
		}

		// Get the string from this column.
		const char *str = rp_list_data_item_get_column_text(item, 0);
		const int drow = ARRAY_SIZE(numeric_data_with_string_prefixes_sorted_asc) - row - 1;
		EXPECT_STREQ(numeric_data_with_string_prefixes_sorted_asc[drow], str) << "checking row " << row;

		// NOTE: g_list_model_get_item() takes a reference on the item object.
		// Drop the reference here to prevent a memory leak.
		g_object_unref(item);
	};

	gtk_sort_list_model_set_sorter(GTK_SORT_LIST_MODEL(sortProxy), nullptr);
	g_object_unref(sorter);
	ASSERT_EQ(rowCount, row) << "Row count does not match the number of rows received";
}

} }

#ifdef HAVE_SECCOMP
const unsigned int rp_gtest_syscall_set = 0;
#endif /* HAVE_SECCOMP */

/**
 * Test suite main function.
 */
extern "C" int gtest_main(int argc, TCHAR *argv[])
{
	fmt::print(stderr, FSTR("GTK{:d} UI frontend test suite: SortFuncs tests.\n\n"), GTK_MAJOR_VERSION);
	fflush(nullptr);

	// coverity[fun_call_w_exception]: uncaught exceptions cause nonzero exit anyway, so don't warn.
	gtk_disable_setlocale();
	::testing::InitGoogleTest(&argc, argv);
	return RUN_ALL_TESTS();
}
