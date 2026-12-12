-- Summaries per language (#160): a number can have one summary per language. All existing
-- summaries are German. The column is added with the default 'de' to fill the existing rows, the
-- default is dropped afterwards, so that every writer must name the language explicitly.
ALTER TABLE SUMMARY ADD COLUMN LANG CHARACTER VARYING(8) DEFAULT 'de' NOT NULL;
ALTER TABLE SUMMARY ALTER COLUMN LANG DROP DEFAULT;
ALTER TABLE SUMMARY DROP CONSTRAINT SUMMARY_PK;
ALTER TABLE SUMMARY ADD CONSTRAINT SUMMARY_PK PRIMARY KEY (PHONE, LANG);
