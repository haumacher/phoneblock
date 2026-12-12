-- Partner exchange: deleted and edited reports (#863,
-- docs/plans/2026-11-23-partner-report-exchange-design.md).
--
-- FEED_REPORTS is the ledger of the partner export (GET /api/partner/reports): one row per exact
-- personal block of a user (USERID, PHONE) with the time of the last change (CHANGED), whether the
-- report was withdrawn (DELETED), and whether the partner has received it (DELIVERED). A removed
-- block that was delivered becomes a deletion, an undelivered one is dropped.
CREATE TABLE FEED_REPORTS (
	USERID BIGINT NOT NULL,
	PHONE CHARACTER VARYING(100) NOT NULL,
	CHANGED BIGINT NOT NULL,
	DELETED BOOLEAN DEFAULT false NOT NULL,
	DELIVERED BOOLEAN DEFAULT false NOT NULL,
	CONSTRAINT FEED_REPORTS_PK PRIMARY KEY (USERID, PHONE)
);
CREATE INDEX FEED_REPORTS_CHANGED_IDX ON FEED_REPORTS (CHANGED);

-- The blocks of the feed window (today 00:00 UTC - 10 days, 11 days back to be safe), as not
-- delivered: the partner is not importing yet, older blocks are never exported. Accounts that no longer exist are left out.
INSERT INTO FEED_REPORTS (USERID, PHONE, CHANGED, DELETED, DELIVERED)
SELECT p.USERID, p.PHONE, p.CREATED, false, false
FROM PERSONALIZATION p
WHERE p.BLOCKED
AND NOT p.WILDCARD
AND p.CREATED >= CAST(EXTRACT(EPOCH FROM CURRENT_TIMESTAMP) AS BIGINT) * 1000 - 11 * 86400000
AND EXISTS (SELECT 1 FROM USERS u WHERE u.ID = p.USERID);
