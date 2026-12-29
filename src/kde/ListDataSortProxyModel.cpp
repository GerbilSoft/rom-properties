/***************************************************************************
 * ROM Properties Page shell extension. (KDE4/KF5)                         *
 * ListDataSortProxyModel.cpp: QSortFilterProxyModel for RFT_LISTDATA.     *
 *                                                                         *
 * Copyright (c) 2012-2026 by David Korth.                                 *
 * SPDX-License-Identifier: GPL-2.0-or-later                               *
 ***************************************************************************/

#include "ListDataSortProxyModel.hpp"

// librpbase
#include "librpbase/RomFields.hpp"
using LibRpBase::RomFields;

// for rp_qsizetype
#include "RpQt.hpp"

#if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
/**
 * Parse a QString as a number.
 * @param str		[in] QStringView
 * @param pbAllNumeric	[out,opt] Set to true if the entire QString is numeric.
 * @return Number
 */
qlonglong ListDataSortProxyModel::parseQString(QStringView str, bool *pbAllNumeric)
#else /* QT_VERSION < QT_VERSION_CHECK(5, 10, 0) */
/**
 * Parse a QString as a number.
 * @param str		[in] QStringRef
 * @param pbAllNumeric	[out,opt] Set to true if the entire QString is numeric.
 * @return Number
 */
qlonglong ListDataSortProxyModel::parseQString(const QStringRef &str, bool *pbAllNumeric)
#endif /* QT_VERSION >= QT_VERSION_CHECK(5, 10, 0) */
{
	rp_qsizetype pos = 0;
	const rp_qsizetype str_size = str.size();
	for (; pos < str_size; pos++) {
		// NOTE: QStringRef::operator[] was added in Qt 5.7.
		const QChar c = str.at(pos);
		if (!c.isDigit()) {
			break;
		}
	}

	const bool isAllNumeric = (pos == str.size());
	if (pbAllNumeric) {
		*pbAllNumeric = isAllNumeric;
	}

	if (isAllNumeric) {
		// Entire string is numeric.
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 2)
		// QStringView::toLongLong() was added in Qt 5.15.2.
		return str.toLongLong();
#elif QT_VERSION >= QT_VERSION_CHECK(5, 1, 0) && QT_VERSION < QT_VERSION_CHECK(5, 10, 0)
		// QStringRef::toLongLong() was added in Qt 5.1.
		return str.toLongLong();
#else /* QT_VERSION < QT_VERSION_CHECK(5, 1, 0) */
		return str.toString().toLongLong();
#endif
	} else if (pos == 0) {
		// None of the string is numeric.
		return 0;
	}

	// Only part of the string is numeric.
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 2)
	// QStringView::toLongLong() was added in Qt 5.15.2.
	return str.toLongLong();
#elif QT_VERSION >= QT_VERSION_CHECK(5, 2, 0) && QT_VERSION < QT_VERSION_CHECK(5, 10, 0)
	// QStringRef::toLongLong() was added in Qt 5.1.
	// QStringRef::mid() was added in Qt 5.2.
	return str.mid(0, pos).toLongLong();
#else /* QT_VERSION < QT_VERSION_CHECK(5, 2, 0) */
	// TODO: Optimize this?
	return str.toString().mid(0, pos).toLongLong();
#endif
}

/**
 * Check if a QChar is an ASCII digit.
 * @param c QChar
 * @return True if it's an ASCII digit; false if not.
 */
static inline bool qc_ascii_isdigit(QChar c)
{
	const uint16_t uc = c.unicode();
	return (uc >= '0' && uc <= '9');
}

/**
 * Numeric comparison function.
 * @param strA
 * @param strB
 * @return True if strA < strB
 */
bool ListDataSortProxyModel::doNumericCompare(const QString &strA, const QString &strB)
{
	if (strA.isEmpty() || strB.isEmpty()) {
		// At least one string is empty.
		return (strA.size() < strB.size());
	}

	// Check for string prefixes.
	rp_qsizetype posA = 0, posB = 0;
	QChar cA = strA[posA];
	QChar cB = strB[posB];
	bool strA_isdigit = qc_ascii_isdigit(cA);
	bool strB_isdigit = qc_ascii_isdigit(cB);
	while (!strA_isdigit || !strB_isdigit) {
		// At least one character is not a digit.
		// Do a standard string comparison until this is no longer the case.
		int diff = (cA.unicode() - cB.unicode());
		if (diff != 0) {
			return (diff < 0);
		}

		// Next character.
		posA++;
		posB++;

		// Are we at the end of a string?
		if (posA >= strA.size() || posB >= strB.size()) {
			// Reached the end of a string.
			return (strA.size() < strB.size());
		}

		cA = strA[posA];
		cB = strB[posB];

		strA_isdigit = qc_ascii_isdigit(cA);
		strB_isdigit = qc_ascii_isdigit(cB);
	}

	// TODO: Use QStringRef or QStringView (5.10) for parseQString()?
	bool okA = false, okB = false;
#ifdef HAVE_QSTRINGVIEW
	const qlonglong valA = parseQString(QStringView(strA.data() + posA, strA.size() - posA), &okA);
	const qlonglong valB = parseQString(QStringView(strB.data() + posB, strB.size() - posB), &okB);
#else /* !HAVE_QSTRINGVIEW */
	const qlonglong valA = parseQString(strA.midRef(posA), &okA);
	const qlonglong valB = parseQString(strB.midRef(posB), &okB);
#endif /* HAVE_QSTRINGVIEW */

	if (valA == valB) {
		// Values are identical.
		if (okA && !okB) {
			// Second string is not fully numeric.
			// strA < strB
			return true;
		} else {
			// Other cases: strA >= strB
			return false;
		}
	}

	return (valA < valB);
}

/**
 * Comparison function.
 * @param source_left
 * @param source_right
 * @return True if source_left < source_right
 */
bool ListDataSortProxyModel::lessThan(const QModelIndex &source_left, const QModelIndex &source_right) const
{
	// Columns must be identical.
	if (source_left.column() != source_right.column()) {
		// Columns don't match. Use standard sorting.
		return super::lessThan(source_left, source_right);
	}

	// Check the sorting method.
	bool bRet;
	switch ((m_sortingMethods >> (source_left.column() * RomFields::COLSORT_BITS)) & RomFields::COLSORT_MASK) {
		default:
			// Unsupported. We'll use standard sorting.
			assert(!"Unsupported sorting method.");
			// fall-through
		case RomFields::COLSORT_STANDARD:
			// Standard sorting.
			bRet = super::lessThan(source_left, source_right);
			break;
		case RomFields::COLSORT_NOCASE: {
			// Case-insensitive sorting.
			const QString strA = source_left.data().toString();
			const QString strB = source_right.data().toString();
			bRet = (QString::compare(strA, strB, Qt::CaseInsensitive) < 0);
			break;
		}
		case RomFields::COLSORT_NUMERIC: {
			// Numeric sorting.
			const QString strA = source_left.data().toString();
			const QString strB = source_right.data().toString();
			bRet = doNumericCompare(strA, strB);
			break;
		}
	}
	return bRet;
}
