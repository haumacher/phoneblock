/*
 * Copyright (c) 2026 Bernhard Haumacher et al. All Rights Reserved.
 */
package de.haumacher.phoneblock.db;

import org.apache.ibatis.annotations.Delete;
import org.apache.ibatis.annotations.Insert;
import org.apache.ibatis.annotations.Select;

import de.haumacher.phoneblock.app.api.model.Rating;

/**
 * Mapper for the partner report exchange (see
 * <code>docs/plans/2026-11-23-partner-report-exchange-design.md</code>).
 *
 * <p>
 * The import records the counted partner reports in the ledger {@code EXTERNAL_REPORTS}, so that
 * repeated windows are skipped and edited or deleted reports can be taken back (#863). The export
 * has its own ledger, see {@link FeedReports}.
 * </p>
 */
public interface ExternalReports {

	/**
	 * A counted partner report as recorded in the ledger.
	 *
	 * @param phone The phone ID of the reported number.
	 * @param created The partner's creation (or last change) time of the counted version.
	 * @param rating The rating the report was counted with.
	 */
	record LedgerRow(String phone, long created, Rating rating) {}

	/**
	 * The ledger row of the report with the given ID of the given source, or <code>null</code> if
	 * it is not counted.
	 */
	@Select("select PHONE, CREATED, RATING from EXTERNAL_REPORTS where SOURCE = #{source} and ID = #{id}")
	LedgerRow getReport(String source, String id);

	/**
	 * Removes the ledger row of a withdrawn or replaced report.
	 */
	@Delete("delete from EXTERNAL_REPORTS where SOURCE = #{source} and ID = #{id}")
	int removeReport(String source, String id);

	/**
	 * Whether the report with the given ID of the given source has already been imported.
	 */
	@Select("select count(1) > 0 from EXTERNAL_REPORTS where SOURCE = #{source} and ID = #{id}")
	boolean hasReport(String source, String id);

	/**
	 * Records an imported partner report.
	 */
	@Insert("""
			insert into EXTERNAL_REPORTS (SOURCE, ID, PHONE, SENDER, CREATED, RATING)
			values (#{source}, #{id}, #{phone}, #{sender}, #{created}, #{rating})
			""")
	void addReport(String source, String id, String phone, String sender, long created, Rating rating);

	/**
	 * Number of reports imported from the given source.
	 */
	@Select("select count(1) from EXTERNAL_REPORTS where SOURCE = #{source}")
	int countReports(String source);

}
